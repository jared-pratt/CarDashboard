#pragma once
// ─────────────────────────────────────────────────────────────────────
//  Telemetry: everything derived from the raw OBD samples — odometer,
//  fuel, trip computer, 0-60 timer, acceleration, power, eco score.
//  One task owns this state (obdTask, or displayTask in DEMO_MODE) and
//  publishes a CarData snapshot under the mutex; renderers only read it.
// ─────────────────────────────────────────────────────────────────────
#include <Preferences.h>
#include "config.h"
#include "obd.h"

static constexpr float KPH2MPH=0.621371192f;
static constexpr float GAL_PER_G_AIR=1.0f/(14.7f*745.0f*3.78541f);

enum LaunchState : uint8_t { L_WAIT, L_READY, L_RUN, L_DONE, L_ABORT };

struct CarData {
  // coolant sanity (see CoolantGuard)
  bool overheat=false; float coolMax=NAN; uint16_t coolGlitches=0; bool coolSuspect=false;
  // live readings (lerped for display)
  float rpm=0, speed_kph=0, coolant_c=0, load_pct=0, throttle=0, iat_c=0, batt_v=12.6f,
        maf_g_s=0, stft=0, ltft=0, timing=0;
  float v[P_COUNT];               // every reading, NAN if never read
  uint32_t usable=0;              // bit per Pid: car supports it and it answers
  bool supKnown=false;
  int gear=0; bool obd_ok=false, engineOn=false; uint8_t link=0;
  uint32_t stamp=0;               // millis() of the last fresh speed sample
  // health
  uint32_t status=0; bool mil=false; uint8_t readyDone=0, readyTotal=0;
  uint8_t nDtc=0; char dtc[8][6]; bool dtcRead=false;
  bool clearArmed=false; uint32_t clearArmedUntil=0; int8_t clearResult=0;
  // distance / fuel
  double odo_mi=STARTING_ODOMETER; float trip_mi=0;
  float fuel_gal=0;               // since last fill-up reset
  float tripFuel_gal=0;           // this drive
  float avgDist_mi=0, avgFuel_gal=0, avgMPG=0;
  float fuelLeft_gal=TANK_GAL, range_mi=0; bool fuelMeasured=false;
  // trip computer
  uint32_t trip_ms=0, moving_ms=0, idle_ms=0; float top_mph=0;
  // dynamics
  float accel_g=0, peakAccel_g=0, peakBrake_g=0;
  float hp=0, tq=0, peakHp=0, peakTq=0;
  // launch timer
  uint8_t launch=L_WAIT; uint32_t launchStart=0; float launchT=0, t30=0, t60=0, tQtr=0, trapMph=0, best60=0, bestQtr=0;
  // eco coach
  float eco=100; uint16_t hardAccel=0, hardBrake=0; float coastPct=0;

  CarData(){ for(int i=0;i<P_COUNT;i++) v[i]=NAN; memset(dtc,0,sizeof(dtc)); }
  bool has(Pid p) const { return !isnan(v[p]); }
  bool can(Pid p) const { return (usable>>p)&1; }
};

// Requests from the button task (handled by the telemetry owner)
static volatile bool reqResetTrip=false, reqResetFuel=false, reqResetAvg=false,
                     reqResetLaunch=false, reqResetPeaks=false, reqDtcAction=false;

// ── Odometer ─────────────────────────────────────────────────────────
// Kept in double: a float near 330,000 can only step in 1/32-mile
// increments. Distance is integrated from timestamped speed samples
// (trapezoid rule), so stale data during a dropout is never counted.
struct Odometer {
  double total=STARTING_ODOMETER, lastSaved=0;
  uint32_t lastMs=0; float lastKph=0;

  void load(){
    Preferences p; p.begin("carcoach",false);
    double base=p.getDouble("odo_base",-1.0);
    if(base!=(double)STARTING_ODOMETER){
      double v=STARTING_ODOMETER;
      if(base<0){   // migrate the old float value if it's ahead of the configured start
        float old=p.getFloat("odo_miles",0.0f);
        if(old>STARTING_ODOMETER&&old<STARTING_ODOMETER+2000.0) v=old;
      }
      total=v;
      p.putDouble("odo_base",(double)STARTING_ODOMETER);
      p.putDouble("odo_d",total);
      Serial.printf("Odometer set to %.1f (base %.1f)\n",total,(double)STARTING_ODOMETER);
    } else {
      total=p.getDouble("odo_d",STARTING_ODOMETER);
      if(!(total>=STARTING_ODOMETER)) total=STARTING_ODOMETER;
      Serial.printf("Loaded odometer: %.2f mi\n",total);
    }
    p.end(); lastSaved=total;
  }
  void save(){ Preferences p; p.begin("carcoach",false); p.putDouble("odo_d",total); p.end(); lastSaved=total; }
  // One sample is held back so a lone glitch can be thrown out: a non-zero speed with zero on both sides,
  // or a jump that would need more than 1.2 g (impossible for this car), is treated as a bad reading.
  uint32_t pendMs=0; float pendKph=0;
  void breakChain(){ lastMs=0; pendMs=0; }
  // returns miles added by this sample
  double sample(float kph,uint32_t ms){
    if(ms==pendMs||ms==lastMs) return 0;
    if(!pendMs){ pendMs=ms; pendKph=kph; return 0; }
    // judge the held-back sample now that we know what came after it
    float k=pendKph;
    if(k>0&&lastKph<=0&&kph<=0) k=0;                                        // lone spike
    if(lastMs&&pendMs>lastMs){ float g=fabsf(k-lastKph)/3.6f/((pendMs-lastMs)/1000.0f)/9.81f; if(g>1.2f) k=lastKph; }
    double mi=0;
    if(lastMs&&(int32_t)(pendMs-lastMs)>0&&(pendMs-lastMs)<=ODO_MAX_GAP_MS){
      mi=0.5*(lastKph+k)*0.621371192*ODO_CORRECTION*(pendMs-lastMs)/3600000.0;
      if(mi>0) total+=mi; else mi=0;
    }
    lastMs=pendMs; lastKph=k; pendMs=ms; pendKph=kph;
    double unsaved=total-lastSaved;
    if(unsaved>=0.1||(kph<1.0f&&unsaved>=0.005)) save();
    return mi;
  }
};

// ── Gear detection ───────────────────────────────────────────────────
// rpm/kph is fixed per gear when the clutch is engaged. Gears are matched
// on a log scale with boundaries halfway between neighbours, confirmed
// after 2 steady samples (~0.4 s), skip-shifts are allowed, and the last
// gear is held for 1.5 s while the clutch is in. Ratios are learned from
// steady cruising and saved, so tire size / gearbox spec errors fix
// themselves.
class GearDetector {
public:
  float learned[NUM_GEARS];
  int gear=0;
  GearDetector(){ for(int g=0;g<NUM_GEARS;g++) learned[g]=nominal(g); }
  // rpm per RAW OBD kph (the detector is fed uncorrected speed, which reads SPEED_CORRECTION low)
  static float nominal(int g){ return GEAR_RATIOS[g]*(1000.0f/60.0f/WHEEL_CIRC_M)*SPEED_CORRECTION; }
  static float signature(){ float s=0; for(int g=0;g<NUM_GEARS;g++) s+=nominal(g)*(g+1); return s; }
  void load(){
    Preferences p; p.begin("carcoach",true);
    // ratios learned for a different GEAR_RATIOS / tire table are thrown away
    float sig=p.getFloat("gearsig",NAN); bool same=!isnan(sig)&&fabsf(sig-signature())<0.01f;
    for(int g=0;g<NUM_GEARS;g++){
      char k[8]; snprintf(k,sizeof(k),"gear%d",g);
      float v=same?p.getFloat(k,NAN):NAN;
      learned[g]=(!isnan(v)&&v>nominal(g)*(1-LEARN_RANGE)&&v<nominal(g)*(1+LEARN_RANGE))?v:nominal(g);
    }
    p.end();
    if(!same){ Serial.println("Gear table changed: learned ratios reset"); save(); }
  }
  void save(){
    Preferences p; p.begin("carcoach",false);
    for(int g=0;g<NUM_GEARS;g++){ char k[8]; snprintf(k,sizeof(k),"gear%d",g); p.putFloat(k,learned[g]); }
    p.putFloat("gearsig",signature());
    p.end(); dirty=false;
    Serial.print("Learned gear ratios (rpm/kph):"); for(int g=0;g<NUM_GEARS;g++) Serial.printf(" %.1f",learned[g]); Serial.println();
  }
  bool dirty=false;
  static constexpr float LEARN_RANGE=0.10f;      // learned ratios stay within ±10% of the table
  // Call once per new speed sample
  int update(float rpm,float kph,uint32_t ms){
    if(isnan(rpm)||isnan(kph)) return gear;
    if(kph<5.0f){ gear=0; cand=0; candN=0; lastR=0; return gear; }
    float r=rpm/kph, tol=0.03f+0.8f/kph;          // integer-kph steps are coarse at low speed
    bool steady=lastR>0&&fabsf(r-lastR)<r*tol; lastR=r;
    int best=-1; float bestD=1e9f;
    for(int g=0;g<NUM_GEARS;g++){ float dd=fabsf(logf(r/learned[g])); if(dd<bestD){ bestD=dd; best=g; } }
    // acceptance window: halfway (in log space) to the neighbouring gears, 18% at the ends
    float lo=best+1<NUM_GEARS?0.5f*logf(learned[best]/learned[best+1]):0.18f;
    float hi=best>0?0.5f*logf(learned[best-1]/learned[best]):0.18f;
    float sd=logf(r/learned[best]);
    bool ok=rpm>=600&&(sd>=0?sd<hi:-sd<lo);
    if(ok&&steady){
      if(best+1==cand) candN++; else { cand=best+1; candN=1; }
      if(candN>=2||cand==gear){ gear=cand; lastMatch=ms; }
      if(gear==cand&&candN>=4){                  // steady cruise: learn the real ratio
        float& L=learned[best]; L+=(r-L)*0.02f;
        float n=nominal(best); L=constrain(L,n*(1-LEARN_RANGE),n*(1+LEARN_RANGE));
        if(best>0&&L>learned[best-1]*0.90f) L=learned[best-1]*0.90f;   // keep gears apart
        if(best+1<NUM_GEARS&&L<learned[best+1]*1.10f) L=learned[best+1]*1.10f;
        dirty=true;
      }
    } else if(ok&&best+1==gear){ lastMatch=ms;    // still in the current gear's window (bumps, gentle throttle)
    } else if(!ok){ candN=0; }
    if(gear&&ms-lastMatch>1500) gear=0;          // clutch in / coasting in neutral
    return gear;
  }
private:
  float lastR=0; int cand=0, candN=0; uint32_t lastMatch=0;
};

// ── Coolant sanity ───────────────────────────────────────────────────
// Engine coolant can't jump 10 °C between two readings a second apart, and
// -40 °C / 215 °C are what a disconnected / shorted sensor (or a garbled
// reply) decode to. A reading is accepted when it's close to the last good
// one, or when the next reading confirms it. Overheat needs >= WARN_TEMP_C
// for 3 s.
struct CoolantGuard {
  float good=NAN, pending=NAN; uint32_t lastAt=0, hotSince=0; uint16_t glitches=0;
  // returns true if this sample was rejected
  bool sample(float raw,uint32_t at){
    if(at==lastAt||isnan(raw)) return false;
    lastAt=at;
    if(raw<=-39.5f||raw>=139.5f){ glitches++; Serial.printf("Coolant glitch: %.0f C rejected (sensor/reply)\n",raw); return true; }
    if(isnan(good)||fabsf(raw-good)<=6.0f){
      if(!isnan(pending)&&fabsf(raw-pending)>3.0f){ glitches++; Serial.printf("Coolant glitch: %.0f C spike rejected (now %.0f C)\n",pending,raw); }
      good=raw; pending=NAN;
    } else if(!isnan(pending)&&fabsf(raw-pending)<=3.0f){ good=raw; pending=NAN; }   // two in a row agree: real change
    else { pending=raw; return true; }
    if(good>=WARN_TEMP_C){ if(!hotSince) hotSince=at; } else hotSince=0;
    return false;
  }
  bool overheat(uint32_t now) const { return hotSince&&(int32_t)(now-hotSince)>=3000&&lastAt&&now-lastAt<8000; }
};

// ── Telemetry owner ──────────────────────────────────────────────────
class Telemetry {
public:
  CarData d;          // working copy, published to the shared snapshot
  Odometer odo;
  GearDetector gears;
  CoolantGuard cool;

  void load(){
    odo.load(); d.odo_mi=odo.total;
    Preferences p; p.begin("carcoach",true);
    fuelGal=p.getFloat("fuel_gal",0.0f);
    avgDist=p.getFloat("avg_d",-1.0f); avgFuel=p.getFloat("avg_f",0.0f);
    if(avgDist<0){   // migrate the old sample-based average as ~1 gallon of history
      float old=p.getFloat("avg_mpg",0.0f);
      avgDist=(old>=5&&old<=60)?old:0; avgFuel=(old>=5&&old<=60)?1.0:0;
    }
    if(!(avgDist>=0&&avgDist<1e7)||!(avgFuel>=0&&avgFuel<1e6)){ avgDist=0; avgFuel=0; }
    d.best60=p.getFloat("best60",0.0f); d.bestQtr=p.getFloat("bestQtr",0.0f);
    p.end();
    gears.load();
    if(!(fuelGal>=0&&fuelGal<100)) fuelGal=0;
    lastSavedFuel=fuelGal; lastSavedAvgFuel=avgFuel;
    _sync(); _updateAvg();
    Serial.printf("Fuel since fill-up %.2f gal, avg %.1f mpg\n",d.fuel_gal,d.avgMPG);
  }

  void disconnected(){ odo.breakChain(); lastSpeedMs=0; lastMafMs=0; d.obd_ok=false; d.engineOn=false; d.gear=0; }

  // Feed one poll cycle of readings. val/at are indexed by Pid.
  void update(const float* val,const uint32_t* at,uint32_t usable,bool supKnown,uint32_t now){
    _handleRequests(now);
    for(int i=0;i<P_COUNT;i++) d.v[i]=val[i];
    d.usable=usable; d.supKnown=supKnown;
    auto f=[&](Pid p,float def){ return isnan(val[p])?def:val[p]; };
    cool.sample(val[P_COOLANT],at[P_COOLANT]);
    d.v[P_COOLANT]=cool.good; d.coolSuspect=!isnan(cool.pending); d.coolGlitches=cool.glitches;
    d.rpm=f(P_RPM,0); d.coolant_c=isnan(cool.good)?0:cool.good; d.load_pct=f(P_LOAD,0);
    d.throttle=f(P_THROTTLE,0); d.iat_c=f(P_IAT,0); d.batt_v=f(P_BATT,12.6f);
    d.maf_g_s=f(P_MAF,0); d.stft=f(P_STFT,0); d.ltft=f(P_LTFT,0); d.timing=f(P_TIMING,0);
    float kph=f(P_SPEED,0);
    d.speed_kph=kph*SPEED_CORRECTION;
    d.obd_ok=true;
    d.stamp=at[P_SPEED];
    d.engineOn=d.rpm>400&&at[P_RPM]&&now-at[P_RPM]<3000;
    d.overheat=d.engineOn&&cool.overheat(now);
    if(d.engineOn&&!isnan(cool.good)&&(isnan(d.coolMax)||cool.good>d.coolMax)) d.coolMax=cool.good;

    // speed-driven stats
    uint32_t sms=at[P_SPEED];
    if(sms&&sms!=lastSpeedMs){
      if(TRANSMISSION_MANUAL) d.gear=gears.update(val[P_RPM],kph,sms);   // automatics: no gear (torque converter slip)
      double mi=odo.sample(kph,sms);
      d.odo_mi=odo.total; tripMi+=mi; avgDist+=mi;
      float mph=kph*SPEED_CORRECTION*KPH2MPH;
      if(lastSpeedMs&&sms-lastSpeedMs<=ODO_MAX_GAP_MS){
        uint32_t dt=sms-lastSpeedMs;
        if(d.engineOn) d.trip_ms+=dt;
        if(mph>1) d.moving_ms+=dt; else if(d.engineOn) d.idle_ms+=dt;
        if(mph>d.top_mph) d.top_mph=mph;
        _accel(mph,sms);
        _launch(mph,sms,lastSpeedMs,lastMph,mi);
        _eco(mph,dt);
      } else { nAcc=0; }
      lastSpeedMs=sms; lastMph=mph;
    }

    // fuel from airflow + trims
    uint32_t mms=at[P_MAF];
    if(mms&&mms!=lastMafMs){
      if(lastMafMs&&mms-lastMafMs<5000&&d.maf_g_s>0.1f){
        float trim=constrain(1.0f+(d.ltft+d.stft)/100.0f,0.5f,2.0f);
        double gal=(double)d.maf_g_s*trim*((mms-lastMafMs)/1000.0)*GAL_PER_G_AIR;
        fuelGal+=gal; tripFuel+=gal; avgFuel+=gal;
      }
      lastMafMs=mms;
    }
    _sync(); _updateAvg();

    // power estimate
    if(d.rpm>600&&d.maf_g_s>0){
      d.hp=d.maf_g_s*HP_PER_GS; d.tq=d.hp*5252.0f/d.rpm;
      if(d.engineOn&&d.hp>d.peakHp) d.peakHp=d.hp;
      if(d.engineOn&&d.rpm>1500&&d.tq>d.peakTq) d.peakTq=d.tq;
    } else { d.hp=0; d.tq=0; }

    // fuel remaining / range
    d.fuelMeasured=!isnan(val[P_FUELLVL])&&at[P_FUELLVL]&&now-at[P_FUELLVL]<120000;
    d.fuelLeft_gal=d.fuelMeasured?val[P_FUELLVL]*TANK_GAL/100.0f:max(0.0f,TANK_GAL-(float)fuelGal);
    float mpg=d.avgMPG>5?d.avgMPG:28.0f;
    d.range_mi=d.fuelLeft_gal*mpg;

    _persist(now);
  }

  void setStatus(uint32_t raw){
    d.status=raw;
    uint8_t A=raw>>24, B=raw>>16, C=raw>>8, D=raw;
    d.mil=A&0x80;
    // continuous monitors (B low bits supported, B high bits incomplete) + non-continuous (C supported, D incomplete)
    uint8_t total=0, notReady=0;
    for(int i=0;i<3;i++){ if(B&(1<<i)){ total++; if(B&(1<<(i+4))) notReady++; } }
    for(int i=0;i<8;i++){ if(C&(1<<i)){ total++; if(D&(1<<i)) notReady++; } }
    d.readyTotal=total; d.readyDone=total-notReady;
  }
  void setDtcs(const OBDReader& o){
    d.nDtc=o.nDtc; d.dtcRead=o.dtcRead; memcpy(d.dtc,o.dtc,sizeof(d.dtc));
  }

private:
  uint32_t lastSpeedMs=0, lastMafMs=0; float lastMph=0;
  double lastSavedFuel=0, lastSavedAvgFuel=0; uint32_t lastFuelSaveMs=0;
  // accel regression window
  static const int NA=8; uint32_t accT[NA]; float accV[NA]; int nAcc=0;
  // launch
  uint32_t lStart=0; double lDist=0; float lPeak=0;
  // eco
  double ecoSum=0, ecoT=0; uint32_t coastMs=0; bool inAccel=false, inBrake=false;

  // Running totals are doubles: adding millionths of a gallon to a float near
  // 10 gal rounds badly. The CarData floats are just for display.
  double tripMi=0, fuelGal=0, tripFuel=0, avgDist=0, avgFuel=0;
  void _sync(){ d.trip_mi=tripMi; d.fuel_gal=fuelGal; d.tripFuel_gal=tripFuel; d.avgDist_mi=avgDist; d.avgFuel_gal=avgFuel; }
  void _updateAvg(){ d.avgMPG=avgFuel>0.02?avgDist/avgFuel:0; }

  void _accel(float mph,uint32_t ms){
    // least-squares slope of speed over the last ~1.2 s: smooth despite 1-km/h steps
    if(nAcc==NA){ memmove(accT,accT+1,sizeof(accT[0])*(NA-1)); memmove(accV,accV+1,sizeof(float)*(NA-1)); nAcc--; }
    accT[nAcc]=ms; accV[nAcc]=mph*0.44704f; nAcc++;
    // times relative to the newest sample, in seconds (no float precision loss at long uptimes)
    auto T=[&](int i){ return -(float)(int32_t)(ms-accT[i])/1000.0f; };
    int s=0; while(s<nAcc-3&&-T(s)>1.2f) s++;
    int n=nAcc-s; if(n<3) return;
    float mt=0,mv=0; for(int i=s;i<nAcc;i++){ mt+=T(i); mv+=accV[i]; } mt/=n; mv/=n;
    float num=0,den=0; for(int i=s;i<nAcc;i++){ num+=(T(i)-mt)*(accV[i]-mv); den+=(T(i)-mt)*(T(i)-mt); }
    if(den<1e-4f) return;
    float g=constrain(num/den/9.81f,-1.2f,1.2f);
    d.accel_g=d.accel_g*0.5f+g*0.5f;
    if(mph>3){ if(d.accel_g>d.peakAccel_g) d.peakAccel_g=d.accel_g; if(-d.accel_g>d.peakBrake_g) d.peakBrake_g=-d.accel_g; }
  }

  // fraction of the way from v0 to v1 at which speed crossed `target`
  static float frac(float target,float v0,float v1){ return v1>v0?constrain((target-v0)/(v1-v0),0.0f,1.0f):1.0f; }
  // seconds from launch start to the crossing between samples t0 and t1 (wrap-safe integer math)
  float crossT(float target,float v0,float v1,uint32_t t0,uint32_t t1) const {
    double r0=(int32_t)(t0-lStart), r1=(int32_t)(t1-lStart);
    return (float)((r0+(r1-r0)*frac(target,v0,v1))/1000.0);
  }
  void _launch(float mph,uint32_t ms,uint32_t prevMs,float prevMph,double mi){
    switch(d.launch){
      case L_WAIT: case L_DONE: case L_ABORT:
        if(mph<0.5f) d.launch=L_READY; break;
      case L_READY:
        if(mph>=1.0f){
          lStart=prevMs+(uint32_t)((ms-prevMs)*frac(1.0f,prevMph,mph)); lDist=mi; lPeak=mph; d.launchStart=lStart; d.launchT=0;
          d.t30=d.t60=d.tQtr=d.trapMph=0; d.launch=L_RUN;
        }
        break;
      case L_RUN: {
        lDist+=mi; if(mph>lPeak) lPeak=mph;
        d.launchT=(int32_t)(ms-lStart)/1000.0f;
        if(!d.t30&&mph>=30) d.t30=crossT(30,prevMph,mph,prevMs,ms);
        if(!d.t60&&mph>=60) d.t60=crossT(60,prevMph,mph,prevMs,ms);
        if(!d.tQtr&&lDist>=0.25){ d.tQtr=d.launchT; d.trapMph=mph; }
        bool lifted=mph<lPeak-4.0f, timeout=d.launchT>40;
        if((d.t60&&d.tQtr)||lifted||timeout){
          d.launch=d.t60?L_DONE:L_ABORT;
          bool save=false;
          if(d.t60&&(!d.best60||d.t60<d.best60)){ d.best60=d.t60; save=true; }
          if(d.tQtr&&(!d.bestQtr||d.tQtr<d.bestQtr)){ d.bestQtr=d.tQtr; save=true; }
          if(save){ Preferences p; p.begin("carcoach",false); p.putFloat("best60",d.best60); p.putFloat("bestQtr",d.bestQtr); p.end(); }
        }
        break; }
    }
  }

  void _eco(float mph,uint32_t dt){
    if(mph<3) return;
    float a=d.accel_g, s=100;
    if(a>0.12f)  s-=(a-0.12f)*260;
    if(a<-0.18f) s-=(-a-0.18f)*260;
    if(d.rpm>3000) s-=(d.rpm-3000)/22.0f;
    s=constrain(s,0.0f,100.0f);
    ecoSum+=s*dt; ecoT+=dt; d.eco=ecoSum/ecoT;
    if(!inAccel&&a>HARD_ACCEL_G){ inAccel=true; d.hardAccel++; } else if(a<HARD_ACCEL_G*0.6f) inAccel=false;
    if(!inBrake&&-a>HARD_BRAKE_G){ inBrake=true; d.hardBrake++; } else if(-a<HARD_BRAKE_G*0.6f) inBrake=false;
    if(mph>15&&d.maf_g_s<3.0f) coastMs+=dt;
    d.coastPct=d.moving_ms?100.0f*coastMs/d.moving_ms:0;
  }

  void _handleRequests(uint32_t now){
    if(reqResetTrip){ reqResetTrip=false;
      tripMi=0; tripFuel=0; d.trip_ms=d.moving_ms=d.idle_ms=0; d.top_mph=0;
      ecoSum=ecoT=0; coastMs=0; d.eco=100; d.hardAccel=d.hardBrake=0; d.coastPct=0; d.coolMax=NAN; }
    if(reqResetFuel){ reqResetFuel=false; fuelGal=0; lastSavedFuel=-1; }
    if(reqResetAvg){ reqResetAvg=false; avgDist=0; avgFuel=0; lastSavedAvgFuel=-1; }
    _sync();
    if(reqResetLaunch){ reqResetLaunch=false; d.best60=d.bestQtr=0; d.t30=d.t60=d.tQtr=0; d.launch=L_WAIT;
      Preferences p; p.begin("carcoach",false); p.putFloat("best60",0); p.putFloat("bestQtr",0); p.end(); }
    if(reqResetPeaks){ reqResetPeaks=false; d.peakHp=d.peakTq=0; d.peakAccel_g=d.peakBrake_g=0; }
    (void)now;
  }

  uint32_t lastGearSave=0;
  void _persist(uint32_t now){
    if(TRANSMISSION_MANUAL&&gears.dirty&&now-lastGearSave>600000){ gears.save(); lastGearSave=now; }
    if(fabs(fuelGal-lastSavedFuel)>=0.01||(now-lastFuelSaveMs>=30000&&fuelGal!=lastSavedFuel)||
       fabs(avgFuel-lastSavedAvgFuel)>=0.05){
      Preferences p; p.begin("carcoach",false);
      p.putFloat("fuel_gal",(float)fuelGal); p.putFloat("avg_d",(float)avgDist); p.putFloat("avg_f",(float)avgFuel);
      p.end();
      lastSavedFuel=fuelGal; lastSavedAvgFuel=avgFuel; lastFuelSaveMs=now;
    }
  }
};
