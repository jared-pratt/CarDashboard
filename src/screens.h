#pragma once
// ─────────────────────────────────────────────────────────────────────
//  Screen registry: what each screen shows, which readings it needs
//  polled while visible, its long-press action, and whether the car
//  supports it. Builders turn CarData into a GaugeSpec / InfoSpec that
//  the active style renders.
// ─────────────────────────────────────────────────────────────────────

enum ScreenAction : uint8_t { A_NONE, A_PEAKS, A_TRIP, A_LAUNCH, A_AVG, A_FILLUP, A_DTC };
struct ScreenDef { const char* name; uint32_t need; uint32_t requireAny; ScreenAction action; };

static const uint32_t SENSOR_PIDS=PBIT(P_O2S2)|PBIT(P_WB24)|PBIT(P_WB34)|PBIT(P_CATTEMP)|PBIT(P_BATT)|
                                  PBIT(P_RUNTIME)|PBIT(P_BARO)|PBIT(P_ABSLOAD)|PBIT(P_CMDEQ)|PBIT(P_FUELSYS);
// Order must match enum ScreenId in config.h
static const ScreenDef SCREENS[S_COUNT]={
  /*S_RPM     */ {"RPM",        PBIT(P_LOAD),                      0,                 A_NONE},
  /*S_MPG     */ {"MPG",        0,                                 0,                 A_NONE},
  /*S_LOAD    */ {"Load",       PBIT(P_LOAD),                      PBIT(P_LOAD),      A_NONE},
  /*S_TIMING  */ {"Timing",     PBIT(P_TIMING),                    PBIT(P_TIMING),    A_NONE},
  /*S_POWER   */ {"Power",      0,                                 PBIT(P_MAF),       A_PEAKS},
  /*S_AIRFLOW */ {"Airflow",    PBIT(P_IAT)|PBIT(P_BARO),          PBIT(P_MAF),       A_NONE},
  /*S_SENSORS */ {"Sensors",    SENSOR_PIDS,                       SENSOR_PIDS,       A_NONE},
  /*S_SPEED   */ {"Speed",      0,                                 0,                 A_NONE},
  /*S_THROTTLE*/ {"Throttle",   PBIT(P_THROTTLE),                  PBIT(P_THROTTLE),  A_NONE},
  /*S_SHIFT   */ {"Shift",      0,                                 0,                 A_NONE},
  /*S_ODO     */ {"Odometer",   0,                                 0,                 A_NONE},
  /*S_TRIP    */ {"Trip",       0,                                 0,                 A_TRIP},
  /*S_ACCEL   */ {"G-force",    0,                                 0,                 A_PEAKS},
  /*S_LAUNCH  */ {"0-60",       0,                                 0,                 A_LAUNCH},
  /*S_ECO     */ {"Eco",        0,                                 0,                 A_TRIP},
  /*S_COOLANT */ {"Coolant",    PBIT(P_COOLANT)|PBIT(P_IAT),       PBIT(P_COOLANT),   A_NONE},
  /*S_AVGMPG  */ {"Avg MPG",    0,                                 0,                 A_AVG},
  /*S_FUELTRIM*/ {"Fuel trim",  PBIT(P_STFT)|PBIT(P_LTFT)|PBIT(P_FUELSYS), PBIT(P_LTFT), A_NONE},
  /*S_FUELUSED*/ {"Fuel used",  PBIT(P_STFT)|PBIT(P_LTFT),         0,                 A_FILLUP},
  /*S_RANGE   */ {"Range",      PBIT(P_FUELLVL),                   0,                 A_FILLUP},
  /*S_HEALTH  */ {"Health",     PBIT(P_STATUS)|PBIT(P_CLRDIST)|PBIT(P_BATT), 0,       A_DTC},
};
static const char* actionName(ScreenAction a){
  switch(a){ case A_PEAKS: return "reset peaks"; case A_TRIP: return "reset trip"; case A_LAUNCH: return "reset best times";
             case A_AVG: return "reset average"; case A_FILLUP: return "I just filled up"; case A_DTC: return "scan / clear codes";
             default: return nullptr; }
}

struct DisplayList { const ScreenId* ids; uint8_t n; };
static const DisplayList DISPLAYS[3]={
  {LEFT_SCREENS,  sizeof(LEFT_SCREENS)/sizeof(LEFT_SCREENS[0])},
  {CENTER_SCREENS,sizeof(CENTER_SCREENS)/sizeof(CENTER_SCREENS[0])},
  {RIGHT_SCREENS, sizeof(RIGHT_SCREENS)/sizeof(RIGHT_SCREENS[0])},
};

static bool screenAvailable(ScreenId id,const CarData& d){
  if(id>=S_COUNT) return false;
  if(id==S_SHIFT&&!TRANSMISSION_MANUAL) return false;   // no gear to show on an automatic
  uint32_t req=SCREENS[id].requireAny;
  if(!req||!d.supKnown) return true;
  return (d.usable&req)!=0;
}
// Next available page index on a display (skips screens the car can't do)
static uint8_t nextPage(int disp,uint8_t cur,const CarData& d){
  const DisplayList& L=DISPLAYS[disp];
  for(int k=1;k<=L.n;k++){ uint8_t i=(cur+k)%L.n; if(screenAvailable(L.ids[i],d)) return i; }
  return cur;
}

// ── Gauge colour palettes (shared by every style) ────────────────────
namespace pal {
  static const uint32_t BLUE=rgb(10,132,255), TEAL=rgb(100,210,255), INDIGO=rgb(94,92,230), PURPLE=rgb(191,90,242);
  static const uint32_t PINK=rgb(255,55,95), RED=rgb(255,69,58), ORANGE=rgb(255,159,10), YELLOW=rgb(255,214,10);
  static const uint32_t GREEN=rgb(48,209,88), MINT=rgb(99,230,226);
}
static void stops(GaugeSpec& g,uint32_t a,uint32_t b,uint32_t c){ g.stops[0]=a; g.stops[1]=b; g.stops[2]=c; }
static void mood(GaugeSpec& g,uint32_t a,uint32_t b){ g.mood[0]=a; g.mood[1]=b; }
static void mood(InfoSpec& s,uint32_t a,uint32_t b){ s.mood[0]=a; s.mood[1]=b; }

static String fuelSysText(float v){
  int a=isnan(v)?0:(int)v;
  if(a&2) return "Closed loop"; if(a&16) return "Closed (fault)";
  if(a&1) return "Open (cold)"; if(a&4) return "Open (decel)"; if(a&8) return "Open (fault)";
  return "--";
}

// Builds the screen. Returns true for a gauge, false for an info list.
static bool buildScreen(ScreenId id,const CarData& d,GaugeSpec& g,InfoSpec& s){
  using namespace pal;
  char b[32];
  float mph=d.speed_kph*KPH2MPH;
  switch(id){
    case S_RPM:
      g.val=d.rpm; g.mx=7000; g.ticks=7; g.tickDiv=1000; g.minorPer=4;
      g.warnFrac=SHIFT_LIGHT_RPM?SHIFT_LIGHT_RPM/7000.0f:2; g.dangerFrac=REDLINE_RPM/7000.0f;
      stops(g,TEAL,INDIGO,PINK); mood(g,BLUE,PURPLE);
      // The number shows the nearest 10 rpm and ignores idle wobble under ~10 rpm (no lag: a real change
      // passes the dead-band at once). The arc still follows the live value.
      { static int shown=0; int r=(int)d.rpm; if(abs(r-shown)>=10||r<100) shown=(r+5)/10*10;
        g.title="RPM"; g.nice="Engine speed"; g.hero=String(shown); }
      if(ECO_UPSHIFT_RPM&&d.gear>=1&&d.gear<NUM_GEARS&&d.rpm>ECO_UPSHIFT_RPM&&d.load_pct<60&&mph>10){
        g.sub="Shift up"; g.subTone=T_WARN;
      } else if(TRANSMISSION_MANUAL) g.sub=d.gear>0?String(String("Gear ")+d.gear):String("Neutral");
      if(d.rpm>=REDLINE_RPM) g.heroTone=T_BAD;
      return true;
    case S_MPG:
      g.valid=(mph>1.0f&&d.maf_g_s>0.1f);
      g.val=g.valid?constrain(d.speed_kph*7.103f/d.maf_g_s,0.0f,99.9f):0;
      g.mx=100; g.ticks=4; g.minorPer=5;
      stops(g,ORANGE,MINT,GREEN); mood(g,GREEN,TEAL);
      g.title=UNITS_METRIC?"ECONOMY":"INSTANT MPG"; g.nice="Right now"; g.unit=U_ECON;
      g.hero=UNITS_METRIC?fmtF(uEcon(g.val),1):String((int)g.val); if(UNITS_METRIC) g.labels=NO_LABELS;
      if(g.valid&&d.maf_g_s<2.5f&&mph>15){ g.sub="Coasting"; g.subTone=T_GOOD; }
      return true;
    case S_LOAD:
      g.valid=d.has(P_LOAD);
      g.val=d.load_pct; g.ticks=5; g.minorPer=4;
      stops(g,MINT,BLUE,PURPLE); mood(g,INDIGO,BLUE);
      g.title="ENGINE LOAD"; g.nice="Engine load"; g.hero=String((int)d.load_pct)+"%";
      if(d.has(P_ABSLOAD)){ snprintf(b,sizeof(b),"Absolute %d%%",(int)d.v[P_ABSLOAD]); g.sub=b; }
      return true;
    case S_TIMING:
      g.valid=d.has(P_TIMING);
      g.val=d.timing; g.mn=-10; g.mx=40; g.ticks=5; g.minorPer=5;
      stops(g,ORANGE,YELLOW,GREEN); mood(g,ORANGE,PURPLE);
      snprintf(b,sizeof(b),"%.1f",d.timing);
      g.title="TIMING"; g.nice="Ignition timing"; g.hero=b; g.heroDegree=true; g.unit="before TDC";
      return true;
    case S_POWER:
      g.val=d.hp; g.mx=140; g.ticks=7; g.minorPer=4; g.valid=d.engineOn;
      stops(g,MINT,BLUE,PINK); mood(g,PURPLE,PINK);
      g.title="POWER"; g.nice="Power (est.)"; g.hero=String((int)roundf(d.hp)); g.unit="hp";
      snprintf(b,sizeof(b),"%d lb-ft",(int)roundf(d.tq)); g.sub=b;
      { static char hint[40]; snprintf(hint,sizeof(hint),"peak %d hp  %d lb-ft",(int)d.peakHp,(int)d.peakTq); g.hint=hint; }
      return true;
    case S_AIRFLOW: {
      g.val=d.maf_g_s; g.mx=100; g.ticks=5; g.minorPer=4; g.valid=d.has(P_MAF);
      stops(g,TEAL,BLUE,INDIGO); mood(g,TEAL,BLUE);
      snprintf(b,sizeof(b),"%.1f",d.maf_g_s);
      g.title="AIRFLOW"; g.nice="Airflow"; g.hero=b; g.unit="g/s";
      if(d.rpm>600){
        float baro=d.has(P_BARO)?d.v[P_BARO]:101.325f;
        float rho=baro*1000.0f/(287.05f*(d.iat_c+273.15f));          // g/L
        float theo=ENGINE_DISPLACEMENT_L*0.5f*(d.rpm/60.0f)*rho;     // g/s at 100% VE
        if(theo>0){ snprintf(b,sizeof(b),"Breathing %d%%",(int)roundf(100*d.maf_g_s/theo)); g.sub=b; }
      }
      return true; }
    case S_SENSORS: {
      s.title="SENSORS"; s.nice="Sensors"; mood(s,TEAL,INDIGO);
      if(d.has(P_BATT)) s.add("Battery",fmtF(d.v[P_BATT],1," V"),d.v[P_BATT]<12.2f?T_BAD:d.v[P_BATT]<13.2f&&d.engineOn?T_WARN:T_NORM);
      float lam=d.has(P_WB34)?d.v[P_WB34]:d.has(P_WB24)?d.v[P_WB24]:NAN;
      if(!isnan(lam)) s.add("Air/fuel",fmtF(lam*14.7f,1,":1"));
      else if(d.has(P_CMDEQ)) s.add("Cmd AFR",fmtF(d.v[P_CMDEQ]*14.7f,1,":1"));
      if(d.has(P_O2S2)) s.add("Rear O2",fmtF(d.v[P_O2S2],2," V"));
      if(d.has(P_CATTEMP)) s.add("Catalyst",fmtF(uTemp(d.v[P_CATTEMP]),0,TEMP_FAHRENHEIT?" F":" C"));
      if(d.has(P_BARO)){
        float ft=(1.0f-powf(d.v[P_BARO]/101.325f,0.190263f))*145366.45f;
        if(UNITS_METRIC) s.add("Elevation",fmtThousands((long)(roundf(ft*0.3048f/10)*10))+" m");
        else s.add("Elevation",fmtThousands((long)(roundf(ft/10)*10))+" ft");
      }
      if(d.has(P_RUNTIME)&&s.n<6) s.add("Engine on",fmtDur((uint32_t)constrain(d.v[P_RUNTIME],0.0f,1e6f)*1000));
      if(d.has(P_FUELSYS)&&s.n<6) s.add("Fuel loop",fuelSysText(d.v[P_FUELSYS]));
      if(!s.n) s.add("Waiting for","data",T_DIM);
      return false; }
    case S_SPEED:   // used by styles without a custom speed screen
      g.val=uSpeed(d.speed_kph); g.mx=SPEED_FULL; g.ticks=6; g.minorPer=4;
      stops(g,TEAL,BLUE,PURPLE); mood(g,BLUE,TEAL);
      g.title="SPEED"; g.nice="Speed"; g.hero=String((int)roundf(uSpeed(d.speed_kph))); g.unit=U_SPEED;
      g.sub=ordinal(d.gear);
      return true;
    case S_THROTTLE:
      g.valid=d.has(P_THROTTLE);
      g.val=constrain(d.throttle,0.0f,100.0f); g.ticks=5; g.minorPer=4;
      stops(g,TEAL,BLUE,PINK); mood(g,TEAL,INDIGO);
      g.title="THROTTLE"; g.nice="Throttle"; g.hero=String((int)g.val)+"%";
      return true;
    case S_ODO:     // fallback for styles without a custom odometer
      s.title="ODOMETER"; s.nice="Odometer"; mood(s,rgb(40,200,140),BLUE);
      s.hero=fmtThousands((long)uDist(d.odo_mi)); s.unit=U_DIST_WORD;
      s.add("Tenths",String((long)(uDist(d.odo_mi)*10.0)%10));
      s.add("Trip",fmtF(uDist(d.trip_mi),1,U_DIST));
      if(d.has(P_CLRDIST)) s.add("Since cleared",fmtThousands((long)(UNITS_METRIC?d.v[P_CLRDIST]:d.v[P_CLRDIST]*KPH2MPH))+U_DIST);
      return false;
    case S_TRIP: {
      s.title="TRIP"; s.nice="This drive"; mood(s,BLUE,MINT);
      s.hero=fmtF(uDist(d.trip_mi),uDist(d.trip_mi)<100?1:0); s.unit=U_DIST_WORD;
      s.add("Drive time",fmtDur(d.trip_ms));
      float hrs=d.moving_ms/3600000.0f;
      s.add("Avg speed",hrs>0.005f?fmtF(uDist(d.trip_mi)/hrs,0,UNITS_METRIC?" km/h":" mph"):String("--"));
      s.add("Fuel",fmtF(uVol(d.tripFuel_gal),2,U_VOL));
      float mpg=d.tripFuel_gal>0.02f?d.trip_mi/d.tripFuel_gal:NAN;
      s.add("Economy",fmtF(uEcon(mpg),1,UNITS_METRIC?" L/100":" mpg"),!isnan(mpg)&&mpg>=30?T_GOOD:T_NORM);
      if(FUEL_PRICE>0) s.add("Cost",String("$")+fmtF(d.tripFuel_gal*FUEL_PRICE,2));
      return false; }
    case S_ACCEL: {
      g.centerZero=true; g.mn=-0.6f; g.mx=0.6f; g.val=constrain(d.accel_g,-0.6f,0.6f); g.ticks=4; g.minorPer=3;
      static const char* const L[]={"-.6","-.3","0",".3",".6"}; g.labels=L;
      g.solid=d.accel_g>=0?TEAL:ORANGE; mood(g,TEAL,ORANGE);
      snprintf(b,sizeof(b),"%+.2f",d.accel_g);
      g.title="G-FORCE"; g.nice="Acceleration"; g.hero=b; g.unit=d.accel_g>=0?"g  accel":"g  braking";
      snprintf(b,sizeof(b),"+%.2f / -%.2f",d.peakAccel_g,d.peakBrake_g); g.sub=b;
      g.hint="peak accel / brake";
      if(fabsf(d.accel_g)>HARD_BRAKE_G) g.heroTone=T_WARN;
      return true; }
    case S_LAUNCH: {
      s.title="0-60 TIMER"; s.nice="0-60 timer"; mood(s,PINK,ORANGE);
      switch(d.launch){
        case L_READY: s.hero="READY"; s.heroTone=T_ACCENT; s.unit="timer starts when you move"; break;
        case L_RUN:   s.hero=fmtF((frameMs-d.launchStart)/1000.0f,1); s.heroTone=T_WARN; s.unit="seconds"; break;
        case L_DONE:  s.hero=fmtF(d.t60,2); s.heroTone=d.t60<=d.best60+0.001f?T_GOOD:T_NORM; s.unit="0-60 mph, seconds"; break;
        case L_ABORT: s.hero="--"; s.heroTone=T_DIM; s.unit="lifted before 60"; break;
        default:      s.hero="--"; s.heroTone=T_DIM; s.unit="stop to arm the timer"; break;
      }
      s.add("0-30",d.t30?fmtF(d.t30,2," s"):String("--"));
      s.add("0-60",d.t60?fmtF(d.t60,2," s"):String("--"));
      if(d.tQtr){ snprintf(b,sizeof(b),"%.1f s @ %d",d.tQtr,(int)uSpeedMph(d.trapMph)); s.add("1/4 mile",b); }
      else s.add("1/4 mile","--");
      s.add("Best 0-60",d.best60?fmtF(d.best60,2," s"):String("--"),T_ACCENT);
      s.add("Best 1/4",d.bestQtr?fmtF(d.bestQtr,1," s"):String("--"),T_ACCENT);
      return false; }
    case S_ECO: {
      s.title="ECO SCORE"; s.nice="Eco score"; mood(s,TEAL,INDIGO);
      s.hero=String((int)roundf(d.eco)); s.unit="this drive, out of 100";
      s.heroTone=d.eco>=80?T_GOOD:d.eco>=60?T_WARN:T_BAD;
      s.add("Hard accel",String(d.hardAccel),d.hardAccel>3?T_WARN:T_NORM);
      s.add("Hard brakes",String(d.hardBrake),d.hardBrake>3?T_WARN:T_NORM);
      s.add("Coasting",fmtF(d.coastPct,0,"%"),d.coastPct>10?T_GOOD:T_NORM);
      s.add("Idling",fmtDur(d.idle_ms));
      s.add("Top speed",fmtF(uSpeedMph(d.top_mph),0,UNITS_METRIC?" km/h":" mph"));
      return false; }
    case S_COOLANT:
      g.valid=d.has(P_COOLANT);
      g.val=uTemp(d.coolant_c); g.mn=uTemp(40); g.mx=uTemp(120); g.ticks=4; g.minorPer=4;
      g.warnFrac=0.75f; g.dangerFrac=(WARN_TEMP_C-40)/80.0f;
      g.solid=d.coolant_c<70?BLUE:d.coolant_c<100?GREEN:d.coolant_c<WARN_TEMP_C?ORANGE:RED;
      mood(g,BLUE,INDIGO);
      g.title="COOLANT"; g.nice="Coolant"; g.hero=String((int)roundf(uTemp(d.coolant_c))); g.heroDegree=true; g.unit=U_TEMP_WORD;
      if(d.coolant_c>=WARN_TEMP_C) g.heroTone=T_BAD; else if(d.coolant_c<60&&g.valid){ g.sub="Warming up"; g.subTone=T_ACCENT; }
      if(!g.sub.length()&&d.has(P_IAT)){ snprintf(b,sizeof(b),"Intake %d%s",(int)roundf(uTemp(d.iat_c)),U_TEMP); g.sub=b; }
      if(!isnan(d.coolMax)){ static char h[40];
        if(d.coolGlitches) snprintf(h,sizeof(h),"max %d%s  -  %u glitches filtered",(int)roundf(uTemp(d.coolMax)),U_TEMP,d.coolGlitches);
        else snprintf(h,sizeof(h),"max %d%s this drive",(int)roundf(uTemp(d.coolMax)),U_TEMP);
        g.hint=h; }
      return true;
    case S_AVGMPG:
      g.valid=d.avgFuel_gal>0.02f; g.val=constrain(d.avgMPG,0.0f,50.0f); g.mx=50; g.ticks=5; g.minorPer=5;
      stops(g,ORANGE,MINT,GREEN); mood(g,GREEN,TEAL);
      g.hero=fmtF(uEcon(d.avgMPG),1); if(UNITS_METRIC) g.labels=NO_LABELS;
      g.title=UNITS_METRIC?"AVG ECONOMY":"AVERAGE MPG"; g.nice="Average economy"; g.unit=U_ECON;
      snprintf(b,sizeof(b),"over %s%s",fmtThousands((long)uDist(d.avgDist_mi)).c_str(),U_DIST); g.sub=b;
      return true;
    case S_FUELTRIM:
      g.valid=d.has(P_LTFT);
      g.val=constrain(d.ltft,-25.0f,25.0f); g.mn=-25; g.mx=25; g.ticks=2; g.minorPer=5; g.centerZero=true;
      g.solid=fabsf(d.ltft)<5?GREEN:fabsf(d.ltft)<12?ORANGE:RED;
      mood(g,MINT,INDIGO);
      snprintf(b,sizeof(b),"%+.1f%%",d.ltft); g.hero=b;
      g.title="FUEL TRIM"; g.nice="Fuel trim";
      g.unit=d.has(P_FUELSYS)&&((int)d.v[P_FUELSYS]&2)?"long term  -  closed loop":"long term";
      snprintf(b,sizeof(b),"Short %+.1f%%",d.stft); g.sub=b;
      if(fabsf(d.ltft)>=12) g.heroTone=T_BAD;
      return true;
    case S_FUELUSED: {
      float trim=constrain(1.0f+(d.ltft+d.stft)/100.0f,0.5f,2.0f);
      float rate=d.maf_g_s*trim*3600.0f*GAL_PER_G_AIR;
      g.val=uVol(rate); g.mx=uVol(3); g.ticks=3; g.minorPer=5;
      stops(g,GREEN,YELLOW,ORANGE); mood(g,ORANGE,PINK);
      snprintf(b,sizeof(b),uVol(d.fuel_gal)<10?"%.3f":"%.2f",uVol(d.fuel_gal));
      g.title="FUEL USED"; g.nice="Fuel used"; g.hero=b; g.unit=UNITS_METRIC?"litres since fill-up":"gal since fill-up";
      snprintf(b,sizeof(b),"%.2f%s/hr",uVol(rate),U_VOL); g.sub=b;
      return true; }
    case S_RANGE: {
      static const char* const L[]={"E","1/4","1/2","3/4","F"};
      g.val=d.fuelLeft_gal; g.mx=TANK_GAL; g.ticks=4; g.minorPer=2; g.labels=L;
      g.lowZones=true; g.dangerFrac=LOW_FUEL_GAL/TANK_GAL; g.warnFrac=0.25f;
      stops(g,RED,YELLOW,GREEN); mood(g,ORANGE,GREEN);
      g.title="RANGE"; g.nice="Range"; g.hero=String("~")+String((int)roundf(uDist(d.range_mi))); g.unit=d.fuelMeasured?U_DIST_WORD:(UNITS_METRIC?"km (estimated)":"miles (estimated)");
      snprintf(b,sizeof(b),"%.1f%s left",uVol(d.fuelLeft_gal),U_VOL); g.sub=b;
      if(d.fuelLeft_gal<LOW_FUEL_GAL){ g.heroTone=T_BAD; g.subTone=T_BAD; }
      if(!d.fuelMeasured) g.hint="hold BTN3 3s after filling up";
      return true; }
    case S_HEALTH: {
      s.title="HEALTH"; s.nice="Engine health"; mood(s,d.mil||d.nDtc?INDIGO:GREEN,BLUE);
      if(d.clearArmed){ s.hero="CLEAR?"; s.heroTone=T_WARN; s.unit="hold BTN3 3s again to clear codes"; }
      else if(!d.dtcRead){ s.hero="..."; s.heroTone=T_DIM; s.unit="reading trouble codes"; }
      else if(d.nDtc){ s.hero=d.dtc[0]; s.heroTone=T_BAD; s.unit=d.mil?"check engine light ON":"stored trouble code"; }
      else if(d.mil){ s.hero="MIL"; s.heroTone=T_BAD; s.unit="check engine light ON"; }
      else { s.hero="OK"; s.heroTone=T_GOOD; s.unit="no trouble codes"; }
      for(int i=d.clearArmed?0:1;i<d.nDtc&&s.n<3;i++){ snprintf(b,sizeof(b),"Code %d",i+1); s.add(b,d.dtc[i],T_BAD); }
      if(d.readyTotal) s.add("Readiness",String(d.readyDone)+"/"+String(d.readyTotal)+" ready",d.readyDone==d.readyTotal?T_GOOD:T_WARN);
      if(d.has(P_CLRDIST)) s.add("Since cleared",fmtThousands((long)(UNITS_METRIC?d.v[P_CLRDIST]:d.v[P_CLRDIST]*KPH2MPH))+U_DIST);
      if(d.has(P_BATT)&&s.n<5) s.add("Battery",fmtF(d.v[P_BATT],1," V"),d.v[P_BATT]<12.2f?T_BAD:T_NORM);
      if(d.coolGlitches&&s.n<5) s.add("Temp glitches",String(d.coolGlitches),T_WARN);
      if(!s.n) s.add("Status","waiting for car",T_DIM);
      return false; }
    default:
      s.title="--"; return false;
  }
}

// Renders one screen in the active style
static void renderScreen(ScreenId id,const CarData& d,const StyleOps& st,bool retroStyle){
  if(retroStyle&&retroLegacy(id,d)) return;
  if(id==S_SPEED&&st.speed){ st.speed(d); return; }
  if(id==S_SHIFT){
    if(st.shift) st.shift(d);
    else { spr.fillScreen(0); genericShift(d,rgb(90,90,96),rgb(60,60,64),st.flash,rgb(0,0,0),rgb(220,220,220),&fonts::DejaVu18); }
    return;
  }
  if(id==S_ODO&&st.odometer){ st.odometer(d); return; }
  GaugeSpec g; InfoSpec s;
  if(buildScreen(id,d,g,s)) st.gauge(g); else st.info(s);
}
