// ─────────────────────────────────────────────────────────────────────
//  CarCoach — 3-display OBD-II dashboard (2006 Corolla CE)
//
//  Core 0: obdTask  — BLE/ELM327 polling, telemetry, trouble codes
//  Core 1: displayTask — renders the three round displays
//          buttonTask  — 10 ms button scan (never blocked by rendering)
//  Shared state: one CarData snapshot guarded by dataMutex.
// ─────────────────────────────────────────────────────────────────────
#include <Arduino.h>
#include <LovyanGFX.hpp>
#include <Preferences.h>
#include "soc/soc.h"
#include "soc/rtc_cntl_reg.h"
#include "esp_task_wdt.h"
#include "config.h"
#include "corolla_bitmap.h"
#include "obd.h"
#include "telemetry.h"
#include "canvas.h"

template<uint8_t CS_PIN>
class GC9A01 : public lgfx::LGFX_Device {
  lgfx::Panel_GC9A01 _panel;
  lgfx::Bus_SPI      _bus;
public:
  GC9A01() {
    { auto cfg = _bus.config();
      cfg.spi_host   = VSPI_HOST; cfg.freq_write = TFT_SPI_HZ;
      cfg.pin_sclk   = TFT_SCK;  cfg.pin_mosi   = TFT_MOSI;
      cfg.pin_miso   = -1;       cfg.pin_dc      = TFT_DC;
      _bus.config(cfg); _panel.setBus(&_bus);
    }
    { auto cfg = _panel.config();
      cfg.pin_cs = CS_PIN; cfg.pin_rst = -1; cfg.pin_busy = -1;
      cfg.memory_width = cfg.panel_width = 240;
      cfg.memory_height = cfg.panel_height = 240;
      cfg.rgb_order = PANEL_BGR; _panel.config(cfg);
    }
    setPanel(&_panel);
  }
};

static GC9A01<TFT1_CS> disp1;
static GC9A01<TFT2_CS> disp2;
static GC9A01<TFT3_CS> disp3;
static lgfx::LovyanGFX* const DISPS[3]={&disp1,&disp2,&disp3};
static Canvas spr(&disp1);        // 16-bit colour, drawn in two 120-px bands
static void initPanels(){
  lgfx::LGFX_Device* d[3]={&disp1,&disp2,&disp3};
  for(auto* p:d){ p->init(); p->invertDisplay(true); p->setRotation(0); p->fillScreen(TFT_BLACK); }
}

static SemaphoreHandle_t dataMutex;
static CarData carData;           // shared snapshot (guarded by dataMutex)
static Telemetry tel;             // owned by obdTask (displayTask in DEMO_MODE)
#if !DEMO_MODE
static OBDReader obd;
#endif

// ── UI state ─────────────────────────────────────────────────────────
enum Theme : uint8_t { TH_RETRO=0, TH_GLASS, TH_GRAPHITE, TH_CLASSIC, TH_SKETCH, TH_HUD, TH_NIGHT, TH_COUNT };
static volatile uint8_t theme=TH_GLASS, brightIdx=0;
static const uint8_t BRIGHT_PCT[]={100,75,50,30,15,8};
static const int NBRIGHT=sizeof(BRIGHT_PCT);
static volatile uint8_t page[3]={0,0,0};
enum UiMode : uint8_t { UI_NORMAL, UI_SUMMARY, UI_PARKED };
static volatile uint8_t uiMode=UI_NORMAL;
static volatile bool uiWake=false, reqSaveUi=false;
static volatile uint32_t holdMs[3]={0,0,0};     // how long each button has been held (for the UI)
static uint32_t frameMs=0;   // one timestamp per frame so both bands animate identically
static int curDisp=0, curPage=0, curPages=0;

// Toasts can be raised from any task
struct Toast { char title[24]; char detail[32]; float level; uint32_t until; int8_t disp; };
static Toast toastState={{0},{0},-1,0,-1};
static portMUX_TYPE toastMux=portMUX_INITIALIZER_UNLOCKED;
static void showToast(const char* title,const char* detail="",float level=-1,int disp=-1,uint32_t ms=1600){
  portENTER_CRITICAL(&toastMux);
  strncpy(toastState.title,title,sizeof(toastState.title)-1); toastState.title[sizeof(toastState.title)-1]=0;
  strncpy(toastState.detail,detail?detail:"",sizeof(toastState.detail)-1); toastState.detail[sizeof(toastState.detail)-1]=0;
  toastState.level=level; toastState.disp=disp; toastState.until=millis()+ms;
  portEXIT_CRITICAL(&toastMux);
}

#include "ui_common.h"
#include "style_retro.h"
#include "style_glass.h"
#include "style_classic.h"
#include "style_sketch.h"
#include "style_hud.h"
#include "style_night.h"
#include "screens.h"

static const StyleOps* const STYLES[TH_COUNT]={&retro::OPS,&glass::OPS,&glass::OPS_GRAPHITE,&classic::OPS,&sketch::OPS,&hud::OPS,&night::OPS};

static int brightLevelFor(int pct){ int best=0; for(int i=0;i<NBRIGHT;i++) if(abs(BRIGHT_PCT[i]-pct)<abs(BRIGHT_PCT[best]-pct)) best=i; return best; }
static void applyBrightness(int pct){
#if TFT_BL>=0
  ledcWrite(0,(uint32_t)(pct*pct*255/10000)); spr.setDim(256);
#else
  spr.setDim(pct*256/100);
#endif
}

// ── Buttons ──────────────────────────────────────────────────────────
//  tap (<HOLD_MS)            next screen on that button's display
//  hold, release 1-3 s       BTN1 brightness · BTN2 style · BTN3 night mode on/off
//  hold 3 s (fires while held) action for that display's screen, if it has one
struct Btn { uint8_t pin; bool raw=false, down=false, fired=false; uint32_t chg=0, t0=0; };
enum BtnEv { EV_NONE, EV_TAP, EV_HOLD, EV_ACTION };
static BtnEv pollBtn(Btn& b,bool hasAction,volatile uint32_t& held){
  uint32_t n=millis(); bool r=!digitalRead(b.pin);
  if(r!=b.raw){ b.raw=r; b.chg=n; }
  if(n-b.chg<25) return EV_NONE;                  // debounce
  if(r&&!b.down){ b.down=true; b.fired=false; b.t0=n; }
  if(b.down) held=n-b.t0;
  if(r&&b.down&&!b.fired&&hasAction&&n-b.t0>=ACTION_HOLD_MS){ b.fired=true; return EV_ACTION; }
  if(!r&&b.down){
    b.down=false; held=0;
    if(b.fired) return EV_NONE;
    return (n-b.t0<HOLD_MS)?EV_TAP:EV_HOLD;
  }
  return EV_NONE;
}
static Btn btns[3];
static uint8_t nightPrevTheme=TH_GLASS, nightPrevBright=0;
static ScreenId currentScreen(int i){ uint8_t p=page[i]; return DISPLAYS[i].ids[p<DISPLAYS[i].n?p:0]; }

static void doAction(int disp){
  ScreenAction a=SCREENS[currentScreen(disp)].action;
  switch(a){
    case A_PEAKS:  reqResetPeaks=true;  showToast("PEAKS RESET","",-1,disp); break;
    case A_TRIP:   reqResetTrip=true;   showToast("TRIP RESET","",-1,disp); break;
    case A_LAUNCH: reqResetLaunch=true; showToast("TIMES RESET","",-1,disp); break;
    case A_AVG:    reqResetAvg=true;    showToast("AVERAGE RESET","",-1,disp); break;
    case A_FILLUP: reqResetFuel=true;   showToast("FILLED UP","fuel counter reset",-1,disp,2200); break;
    case A_DTC:    reqDtcAction=true;   break;
    default: break;
  }
}
static void checkButtons(){
  CarData snap; bool got=false;
  for(int i=0;i<3;i++){
    bool hasAction=uiMode==UI_NORMAL&&SCREENS[currentScreen(i)].action!=A_NONE;
    BtnEv e=pollBtn(btns[i],hasAction,holdMs[i]);
    if(e==EV_NONE) continue;
    if(uiMode!=UI_NORMAL){ uiWake=true; continue; }        // first press just wakes the screens
    switch(e){
      case EV_TAP:
        if(!got){ xSemaphoreTake(dataMutex,portMAX_DELAY); snap=carData; xSemaphoreGive(dataMutex); got=true; }
        page[i]=nextPage(i,page[i],snap); reqSaveUi=true; break;
      case EV_HOLD:
        if(i==0){
          brightIdx=(brightIdx+1)%NBRIGHT; reqSaveUi=true;
          char b[8]; snprintf(b,sizeof(b),"%d%%",BRIGHT_PCT[brightIdx]);
          showToast("BRIGHTNESS",b,BRIGHT_PCT[brightIdx]/100.0f);
        } else if(i==1){
          theme=(theme+1)%TH_COUNT; reqSaveUi=true; showToast(STYLES[theme]->name,"display style");
        } else {
          if(theme!=TH_NIGHT){ nightPrevTheme=theme; nightPrevBright=brightIdx; theme=TH_NIGHT; brightIdx=brightLevelFor(15); showToast("NIGHT MODE","hold again to exit"); }
          else { theme=nightPrevTheme==TH_NIGHT?TH_GLASS:nightPrevTheme; brightIdx=nightPrevBright; showToast("DAY MODE",STYLES[theme]->name); }
          reqSaveUi=true;
        }
        break;
      case EV_ACTION: doAction(i); break;
      default: break;
    }
  }
}
void buttonTask(void*){ for(;;){ checkButtons(); vTaskDelay(pdMS_TO_TICKS(10)); } }

// ── Publishing the snapshot ──────────────────────────────────────────
static void publish(uint8_t link){
  xSemaphoreTake(dataMutex,portMAX_DELAY);
  carData=tel.d; carData.link=link;
  xSemaphoreGive(dataMutex);
}

#if DEMO_MODE
static void updateDemo(){
  static uint32_t t0=millis(); uint32_t now=millis(); float t=(now-t0)/1000.0f;
  const float half=6.0f; float phase=fmodf(t,half*2.0f);
  float mph=(phase<half)?80.0f*(phase/half):80.0f*(1.0f-((phase-half)/half));
  float kph=mph*1.60934f,rpm=850.0f+mph*34.0f+180.0f*sinf(t*2.0f);
  float load=constrain(18.0f+mph*0.7f,0.0f,100.0f);
  static float val[P_COUNT]; static uint32_t at[P_COUNT];
  for(int i=0;i<P_COUNT;i++){ val[i]=NAN; at[i]=now; }
  val[P_RPM]=max(800.0f,rpm); val[P_SPEED]=roundf(kph); val[P_COOLANT]=88.0f+4.0f*sinf(t*0.2f); val[P_LOAD]=load;
  val[P_THROTTLE]=(phase<half)?(20.0f+mph*0.75f):(10.0f+mph*0.45f);
  val[P_MAF]=1.5f+load*0.12f+rpm*0.002f; val[P_BATT]=14.1f+0.15f*sinf(t*0.3f); val[P_IAT]=24.0f+2.0f*sinf(t*0.4f);
  val[P_STFT]=3.0f*sinf(t*0.7f); val[P_LTFT]=4.2f; val[P_TIMING]=8.0f+load*0.2f;
  val[P_FUELSYS]=2; val[P_O2S2]=0.68f+0.1f*sinf(t*3); val[P_RUNTIME]=t; val[P_CLRDIST]=1996;
  val[P_BARO]=86; val[P_WB34]=1.0f+0.02f*sinf(t*2.2f); val[P_CATTEMP]=520; val[P_ABSLOAD]=load*0.8f; val[P_CMDEQ]=1.0f;
  uint32_t usable=0xFFFFFFFF&~PBIT(P_FUELLVL);
  tel.update(val,at,usable,true,now);
  tel.setStatus(0x00076500);
  tel.d.dtcRead=true;
  int gear=0;
  if(mph>2){if(mph<12)gear=1;else if(mph<22)gear=2;else if(mph<35)gear=3;else if(mph<52)gear=4;else gear=5;}
  tel.d.gear=gear;
  publish(OBDReader::LINK_OK);
}
#else
// ── OBD polling ──────────────────────────────────────────────────────
// One request at a time. RPM goes every other request whenever it's due (the
// shift light, gear and the needle all hang off it), and the rest share the
// other half by how overdue each is (age / its target period). On a slow
// K-line car (~7 requests/s) RPM refreshes ~3-4x a second instead of once per
// sweep of every reading; on a fast CAN car everything just runs at its target.
static const uint32_t NEVER=0xFFFFFFFF;
static const uint32_t RPM_MS=100;
struct PollRule { uint32_t hot, cold; };   // target ms between reads when on screen / in the background
static const PollRule RULES[P_COUNT]={
  /*RPM*/{RPM_MS,RPM_MS}, /*SPEED*/{250,400}, /*COOLANT*/{1000,5000}, /*LOAD*/{300,5000}, /*THROTTLE*/{250,NEVER}, /*MAF*/{400,800},
  /*BATT*/{3000,30000}, /*IAT*/{3000,30000}, /*STFT*/{500,3000}, /*LTFT*/{2000,5000}, /*TIMING*/{300,NEVER},
  /*STATUS*/{5000,60000}, /*FUELSYS*/{2000,NEVER}, /*O2S2*/{500,NEVER}, /*RUNTIME*/{5000,NEVER}, /*FUELLVL*/{10000,30000},
  /*CLRDIST*/{30000,NEVER}, /*BARO*/{30000,120000}, /*WB24*/{500,NEVER}, /*WB34*/{500,NEVER}, /*CATTEMP*/{2000,NEVER},
  /*ABSLOAD*/{1000,NEVER}, /*CMDEQ*/{1000,NEVER}
};
static uint32_t visibleNeeds(bool& healthVisible){
  uint32_t m=0; healthVisible=false;
  for(int i=0;i<3;i++){ ScreenId id=currentScreen(i); m|=SCREENS[id].need; if(id==S_HEALTH) healthVisible=true; }
  return m;
}

static uint32_t nextDtc=0, lastStatusAt=0;
static void obdStep(){
    static uint32_t lastLog=0;
    if(millis()-lastLog>=10000){ lastLog=millis(); obd.logStatus(); }
    if(!obd.connected){
      tel.disconnected(); publish(obd.link);
      obd.begin();
      if(!obd.connected){ publish(obd.link); vTaskDelay(pdMS_TO_TICKS(2000)); return; }
#if PID_TEST
      obd.probePIDs();
#endif
      nextDtc=millis()+3000;
    }
    if(obd.wedged()){ publish(OBDReader::LINK_RESET); obd.recover(); return; }

    uint32_t now=millis();
    bool healthVis; uint32_t vis=visibleNeeds(healthVis);
    if(tel.d.coolSuspect||tel.d.coolant_c>=WARN_TEMP_C-8) vis|=PBIT(P_COOLANT);   // near the limit / unconfirmed: check every second
    int ok=0;
    static bool lastWasRpm=false;
    bool rpmDue=obd.usable(P_RPM)&&now-obd.tried[P_RPM]>=RPM_MS;
    int best=-1; float bestScore=1.0f;
    for(int p=1;p<P_COUNT;p++){                     // everything but RPM: most overdue first
      bool vb=(vis>>p)&1; uint32_t iv=vb?RULES[p].hot:RULES[p].cold;
      if(iv==NEVER||!obd.usable((Pid)p)) continue;
      float score=(float)(now-obd.tried[p])/iv;
      if(score>=bestScore){ bestScore=score; best=p; }
    }
    if(rpmDue&&(!lastWasRpm||best<0)){ ok+=obd.read(P_RPM); lastWasRpm=true; }
    else if(best>=0){ ok+=obd.read((Pid)best); lastWasRpm=false; }
    else { vTaskDelay(pdMS_TO_TICKS(5)); return; }  // fast link, nothing due yet
    if(!obd.connected) return;
    now=millis();
    if(!ok) obd.markNoData();
    else if(!obd.supKnown||!obd.fastProbed) obd.carAwake();

    // health
    if(obd.at[P_STATUS]&&obd.at[P_STATUS]!=lastStatusAt){
      lastStatusAt=obd.at[P_STATUS]; tel.setStatus(obd.raw[P_STATUS]);
      if((uint8_t)obd.val[P_STATUS]!=tel.d.nDtc) nextDtc=now;       // count changed: re-read codes
    }
    if(reqDtcAction){
      reqDtcAction=false;
      if(tel.d.clearArmed&&(int32_t)(tel.d.clearArmedUntil-now)>0){
        bool cleared=obd.clearDTCs(); tel.d.clearArmed=false;
        showToast(cleared?"CODES CLEARED":"CLEAR FAILED",cleared?"check engine light off":"try engine off, key on",-1,-1,3000);
        nextDtc=now+1500; obd.tried[P_STATUS]=0;
      } else if(tel.d.nDtc||tel.d.mil){
        tel.d.clearArmed=true; tel.d.clearArmedUntil=now+10000;
        showToast("CLEAR CODES?","hold BTN3 3s again",-1,2,3000);
      } else { nextDtc=now; showToast("SCANNING","reading trouble codes",-1,2); }
    }
    if(tel.d.clearArmed&&(int32_t)(now-tel.d.clearArmedUntil)>0) tel.d.clearArmed=false;
    if(ok&&(int32_t)(now-nextDtc)>=0){
      if(obd.readDTCs()>=0) tel.setDtcs(obd);
      nextDtc=now+(healthVis?30000:300000);
    }

    uint32_t usable=0; for(int p=0;p<P_COUNT;p++) if(obd.usable((Pid)p)) usable|=PBIT(p);
    tel.update(obd.val,obd.at,usable,obd.supKnown,now);
    publish(obd.link);
    if(!ok) vTaskDelay(pdMS_TO_TICKS(400));        // car off: don't hammer the adapter
    else    vTaskDelay(1);
}
void obdTask(void*){ for(;;) obdStep(); }
#endif

// ── Overlays ─────────────────────────────────────────────────────────
static void holdRing(int i,const StyleOps& st){
  uint32_t h=holdMs[i]; if(h<350) return;
  bool hasAction=SCREENS[currentScreen(i)].action!=A_NONE&&uiMode==UI_NORMAL;
  float f=clamp01((float)h/(hasAction?ACTION_HOLD_MS:HOLD_MS));
  aaArc(116,2.5f,-90,360*f,h>=HOLD_MS?st.flash:rgb(230,230,230));
  if(h>=HOLD_MS){
    static const char* const REL[3]={"release: brightness","release: next style","release: night mode"};
    const char* act=hasAction?actionName(SCREENS[currentScreen(i)].action):nullptr;
    // with an action available, alternate between what releasing and what holding will do
    char b[40]; if(act&&h<ACTION_HOLD_MS&&(h/800)%2) snprintf(b,sizeof(b),"3 s: %s",act); else snprintf(b,sizeof(b),"%s",REL[i]);
    st.chip(b);
  }
}
static const char* linkText(uint8_t l){
  switch(l){ case OBDReader::LINK_SCAN: return "searching for OBD adapter"; case OBDReader::LINK_INIT: return "connecting...";
             case OBDReader::LINK_NODATA: return "car not responding"; case OBDReader::LINK_RESET: return "resetting adapter"; default: return nullptr; }
}

// Trip summary shown after the engine turns off
static void summaryScreen(int i,const CarData& d,const StyleOps& st){
  InfoSpec s;
  if(i==0){
    s.title="TRIP"; s.nice="Trip summary"; s.hero=fmtF(uDist(d.trip_mi),1); s.unit=U_DIST_WORD;
    s.add("Drive time",fmtDur(d.trip_ms));
    float hrs=d.moving_ms/3600000.0f; s.add("Avg speed",hrs>0.005f?fmtF(uDist(d.trip_mi)/hrs,0,UNITS_METRIC?" km/h":" mph"):String("--"));
    s.add("Top speed",fmtF(uSpeedMph(d.top_mph),0,UNITS_METRIC?" km/h":" mph"));
  } else if(i==1){
    float mpg=d.tripFuel_gal>0.02f?d.trip_mi/d.tripFuel_gal:NAN;
    s.title="ECONOMY"; s.nice="Trip economy"; s.hero=fmtF(uEcon(mpg),1); s.unit=UNITS_METRIC?"L/100 km this drive":"mpg this drive";
    s.heroTone=!isnan(mpg)&&mpg>=30?T_GOOD:T_NORM;
    s.add("Fuel",fmtF(uVol(d.tripFuel_gal),2,U_VOL));
    if(FUEL_PRICE>0) s.add("Cost",String("$")+fmtF(d.tripFuel_gal*FUEL_PRICE,2));
    s.add("Range left",String("~")+String((int)uDist(d.range_mi))+U_DIST,d.fuelLeft_gal<LOW_FUEL_GAL?T_BAD:T_NORM);
  } else {
    s.title="DRIVING"; s.nice="How you drove"; s.hero=String((int)roundf(d.eco)); s.unit="eco score";
    s.heroTone=d.eco>=80?T_GOOD:d.eco>=60?T_WARN:T_BAD;
    s.add("Hard accel",String(d.hardAccel)); s.add("Hard brakes",String(d.hardBrake));
    s.add("Coasting",fmtF(d.coastPct,0,"%"));
  }
  s.mood[0]=pal::BLUE; s.mood[1]=pal::MINT;
  st.info(s);
}

// Screens that show something that changes every moment (redrawn every frame); the rest redraw every SLOW_SCREEN_MS
static const bool SCREEN_LIVE[S_COUNT]={ /*RPM*/1,/*MPG*/1,/*Load*/1,/*Timing*/1,/*Power*/1,/*Airflow*/1,/*Sensors*/0,/*Speed*/1,
  /*Throttle*/1,/*Shift*/1,/*Odo*/0,/*Trip*/0,/*G-force*/1,/*0-60*/1,/*Eco*/0,/*Coolant*/0,/*AvgMPG*/0,/*FuelTrim*/1,/*FuelUsed*/0,/*Range*/0,/*Health*/0 };
static const uint32_t SLOW_SCREEN_MS=700;
static CarData smooth; static bool smoothInit=false;
static uint32_t perfDrawUs[3]={0,0,0}; static ScreenId perfScreen[3]={S_RPM,S_RPM,S_RPM};
static uint32_t offSince=0, modeSince=0, lastInvalidate=0, statT=0, frames=0;
static uint8_t seenDtc=0; static uint32_t dtcAlertUntil=0, fuelAlertUntil=0; static bool fuelAlerted=false, drove=false;
static int lastPct=-1;
static void displayStep(){
#if DEMO_MODE
    updateDemo();
#endif
    if(reqSaveUi){
      reqSaveUi=false;
      Preferences p; p.begin("carcoach",false);
      p.putUChar("theme",theme); p.putUChar("bright",brightIdx);
      p.putUChar("pg0",page[0]); p.putUChar("pg1",page[1]); p.putUChar("pg2",page[2]); p.end();
    }
    uint32_t now=millis();
    CarData snap;
    xSemaphoreTake(dataMutex,portMAX_DELAY); snap=carData; xSemaphoreGive(dataMutex);

    // smooth the needles; everything else is used as-is
    if(!smoothInit&&snap.obd_ok){ smooth=snap; smoothInit=true; }
    // time-based easing (~100 ms time constant) so needles feel the same at any frame rate
    static uint32_t lastFrame=0; float dt=lastFrame?(now-lastFrame)/1000.0f:0.033f; lastFrame=now;
    CarData sm=snap; const float k=1.0f-expf(-constrain(dt,0.0f,0.5f)/0.10f);
    #define LERP(f) sm.f=smooth.f+(snap.f-smooth.f)*k
    LERP(rpm); LERP(speed_kph); LERP(load_pct); LERP(coolant_c); LERP(throttle); LERP(maf_g_s);
    LERP(batt_v); LERP(stft); LERP(ltft); LERP(timing); LERP(iat_c); LERP(accel_g); LERP(hp); LERP(tq);
    #undef LERP
    smooth=sm;
    updateCenterSceneMotion(sm.speed_kph);

    // engine-off trip summary → parked
    if(snap.engineOn){ offSince=0; if(snap.trip_mi>0.3f) drove=true; }
    else if(!offSince) offSince=now;
    uint8_t mode=uiMode;
    if(mode==UI_NORMAL&&!DEMO_MODE&&drove&&offSince&&now-offSince>5000){ mode=UI_SUMMARY; modeSince=now; drove=false; }
    else if(mode!=UI_NORMAL&&(snap.engineOn||uiWake)){ mode=UI_NORMAL; }
    else if(mode==UI_SUMMARY&&now-modeSince>TRIP_SUMMARY_MS){ mode=UI_PARKED; }
    uiWake=false; uiMode=mode;

    int pct=BRIGHT_PCT[brightIdx<NBRIGHT?brightIdx:0]; if(mode==UI_PARKED) pct=min(pct,8);
    if(pct!=lastPct){ applyBrightness(pct); lastPct=pct; }
    if(now-lastInvalidate>5000){ spr.invalidate(); lastInvalidate=now; }   // periodic full refresh (recovers from panel glitches)

    // alerts
    if(snap.nDtc>seenDtc){ dtcAlertUntil=now+8000; } seenDtc=snap.nDtc;
    if(!fuelAlerted&&snap.engineOn&&snap.fuelLeft_gal<LOW_FUEL_GAL&&snap.obd_ok){ fuelAlerted=true; fuelAlertUntil=now+6000; }
    bool overheat=snap.obd_ok&&snap.overheat&&(now/500)%4!=3;
    bool shiftFlash=SHIFT_LIGHT_RPM&&snap.engineOn&&snap.rpm>=SHIFT_LIGHT_RPM&&(now/90)%2;
    Toast t; portENTER_CRITICAL(&toastMux); t=toastState; portEXIT_CRITICAL(&toastMux);
    bool toastOn=(int32_t)(t.until-now)>0;
    const char* link=DEMO_MODE?nullptr:(snap.obd_ok&&snap.link==OBDReader::LINK_OK?nullptr:linkText(snap.link));

    const StyleOps& st=*STYLES[theme<TH_COUNT?theme:0];
    bool isRetro=theme==TH_RETRO;
    frameMs=now;
    static uint32_t lastDraw[3]={0,0,0}; static int lastKey[3]={-1,-1,-1}; static bool lastOver[3]={false,false,false};
    for(int i=0;i<3;i++){
      curDisp=i;
      if(page[i]>=DISPLAYS[i].n) page[i]=0;
      ScreenId id=currentScreen(i);
      if(mode==UI_PARKED) id=(i==0)?S_TRIP:(i==1)?S_ODO:S_RANGE;
      // Screens whose numbers change slowly (trip, odometer, coolant...) only redraw ~4x a second, so the
      // CPU goes to the live ones (RPM, speed...). Anything overlaid on a display redraws it every frame.
      { bool over=(toastOn&&(t.disp<0||t.disp==i))||holdMs[i]>=350||overheat||shiftFlash||(i==1&&link&&mode==UI_NORMAL)
                  ||(i==1&&(int32_t)(dtcAlertUntil-now)>0)||(i==2&&(int32_t)(fuelAlertUntil-now)>0);
        int key=(int)id|(theme<<8)|(mode<<12)|(page[i]<<16)|(lastPct<<20);
        bool slow=mode==UI_NORMAL&&!SCREEN_LIVE[id];
        bool same=key==lastKey[i]&&!over&&!lastOver[i];
        lastOver[i]=over;
        if(slow&&same&&now-lastDraw[i]<SLOW_SCREEN_MS) continue;
        lastKey[i]=key; lastDraw[i]=now; }
      curPage=page[i]; curPages=mode==UI_NORMAL?DISPLAYS[i].n:0;
      uint32_t d0=spr.drawUs; perfScreen[i]=id;
      spr.frame(DISPS[i],i,[&]{
        if(mode==UI_SUMMARY) summaryScreen(i,sm,st);
        else renderScreen(id,sm,st,isRetro);
        if(shiftFlash) aaArc(115,5,0,360,st.flash);
        if(overheat){ char b[16]; snprintf(b,sizeof(b),"%d %s",(int)roundf(uTemp(snap.coolant_c)),U_TEMP); st.alert("OVERHEAT",b); }
        else if(i==1&&(int32_t)(dtcAlertUntil-now)>0&&snap.nDtc){
          String codes; for(int c=0;c<snap.nDtc&&c<3;c++){ if(c) codes+="  "; codes+=snap.dtc[c]; }
          st.alert("CHECK ENGINE",codes);
        }
        else if(i==2&&(int32_t)(fuelAlertUntil-now)>0){ char b[24]; snprintf(b,sizeof(b),"~%d mi left",(int)snap.range_mi); st.alert("LOW FUEL",b); }
        if(i==1&&link&&mode==UI_NORMAL) st.chip(link);
        if(toastOn&&(t.disp<0||t.disp==i)) st.toast(t.title,String(t.detail),t.level);
        holdRing(i,st);
      });
      perfDrawUs[i]+=spr.drawUs-d0;
    }
    spr.flush();
    frames++;
    if(now-statT>=10000){
      float f=frames?frames:1;
      Serial.printf("[perf] %.1f fps | per frame: drawing %.1f ms, waiting on SPI %.1f ms | pushed %u / skipped %u bands | %s buffer | heap %u (min %u)\n",
        frames*1000.0f/(now-statT),spr.drawUs/1000.0f/f,spr.waitUs/1000.0f/f,spr.pushes,spr.skips,
        spr.dual?"double":"single",ESP.getFreeHeap(),ESP.getMinFreeHeap());
      Serial.printf("[perf] %s style | per display: %s %.0f ms, %s %.0f ms, %s %.0f ms\n",st.name,
        SCREENS[perfScreen[0]].name,perfDrawUs[0]/1000.0f/f,SCREENS[perfScreen[1]].name,perfDrawUs[1]/1000.0f/f,SCREENS[perfScreen[2]].name,perfDrawUs[2]/1000.0f/f);
      Serial.printf("[perf] per frame: ink strokes %.0f ms (%lu lines), per-pixel shading %.0f ms, background %.0f ms, text %.0f ms\n",
        spr.tWedge/1000.0f/f,(unsigned long)(spr.nWedge/f),spr.tShade/1000.0f/f,spr.tGrid/1000.0f/f,spr.tText/1000.0f/f);
      spr.tWedge=spr.tShade=spr.tGrid=spr.tText=spr.nWedge=0;
      perfDrawUs[0]=perfDrawUs[1]=perfDrawUs[2]=0;
      frames=0; statT=now; spr.pushes=spr.skips=0; spr.drawUs=spr.waitUs=0;
    }
    vTaskDelay(pdMS_TO_TICKS(mode==UI_PARKED?800:4));
}
void displayTask(void*){ statT=millis(); for(;;) displayStep(); }

static void bootAnimation(){
  const int carY=103, roadY=162, step=50;
  for(int vx=-(int)COROLLA_W;vx<=720;vx+=step){
    for(int d=0;d<3;d++){
      int localX=vx-d*240;
      spr.frame(DISPS[d],[&]{
        spr.fillScreen(C(5,5,10));
        spr.fillRect(0,roadY,240,240-roadY,C(12,12,12));
        spr.drawFastHLine(0,roadY,240,C(65,65,65));
        for(int i=0;i<4;i++){
          int lineEnd=localX-4-i*4,lineLen=22+i*10,lineStart=lineEnd-lineLen,ly=carY+22+i*6;
          int ds=max(0,lineStart),de=min(239,lineEnd);
          if(ds<de) spr.drawFastHLine(ds,ly,de-ds,C(160-i*35,160-i*35,160-i*35));
        }
        draw1BPPBitmap(localX,carY,corolla_bits,COROLLA_W,COROLLA_H,C(255,255,255),true);
      });
    }
    delay(20);
  }
  for(int d=0;d<3;d++) spr.frame(DISPS[d],[&]{ spr.fillScreen(TFT_BLACK); });
  spr.flush();
}

#if COLOR_TEST
static void colorTest(){
  for(int d=0;d<3;d++) spr.frame(DISPS[d],[&]{
    spr.fillScreen(TFT_BLACK);
    const uint32_t cols[4]={rgb(255,0,0),rgb(0,255,0),rgb(0,0,255),rgb(255,255,255)};
    const char* names[4]={"R","G","B","W"};
    for(int i=0;i<4;i++){
      spr.fillRect(30+i*45,50,45,120,cols[i]);
      spr.setTextDatum(textdatum_t::middle_center); spr.setTextSize(2); spr.setTextColor(C(255,255,255));
      spr.drawString(names[i],52+i*45,35);
    }
    for(int x=30;x<210;x++){ int v=(x-30)*255/179; spr.drawFastVLine(x,180,20,rgb(v,v,v)); }
  });
  spr.flush();
  delay(5000);
}
#endif

#if BENCH_AT_BOOT
// One-off micro-benchmark: cycles per operation on this chip (prints once at boot)
static void bench(){
  volatile float sink=0; float x=1.2345f, y=0.678f; const int N=20000; uint32_t c0,c1;
  #define BENCH(name,expr) c0=ESP.getCycleCount(); for(int i=0;i<N;i++){ x+=0.0001f; y+=0.00007f; sink+=(expr); } c1=ESP.getCycleCount(); \
    Serial.printf("  %-14s %5.1f cycles\n",name,(c1-c0)/(float)N);
  Serial.println("[bench] per operation (incl. ~loop overhead):");
  BENCH("loop+add",x*y);
  BENCH("divide",x/y);
  BENCH("sqrtf",sqrtf(x+y));
  BENCH("floorf",floorf(x*7.3f));
  BENCH("fastAtan2Deg",fastAtan2Deg(y-0.5f,x-1.0f));
  BENCH("noise1",noise1(x*3.0f,7));
  BENCH("hashf",hashf((int)(x*1000),(int)(y*1000),3));
  BENCH("sinf",sinf(x));
  BENCH("fsqrt",fsqrt(x+y));
  BENCH("ffloor",(float)ffloor(x*7.3f));
  uint16_t px[64]={0}; int k=0;
  c0=ESP.getCycleCount(); for(int i=0;i<N;i++){ Canvas::multiply(&px[k&63],rgb(120,140,160),180); k++; } c1=ESP.getCycleCount();
  Serial.printf("  %-14s %5.1f cycles\n","multiply",(c1-c0)/(float)N);
  c0=ESP.getCycleCount(); for(int i=0;i<N;i++){ Canvas::blend(&px[k&63],rgb(120,140,160),180); k++; } c1=ESP.getCycleCount();
  Serial.printf("  %-14s %5.1f cycles\n","blend",(c1-c0)/(float)N);
  Serial.printf("  CPU %u MHz\n",(unsigned)getCpuFrequencyMhz());
  #undef BENCH
}
#endif

void setup(){
  WRITE_PERI_REG(RTC_CNTL_BROWN_OUT_REG, 0);  // prevent BLE radio current spike from triggering reset
  Serial.begin(115200);delay(300);
  Serial.println("===== CARCOACH BOOT =====");
  Serial.printf("DEMO_MODE = %d\n",DEMO_MODE);
  btns[0].pin=BTN1_PIN; btns[1].pin=BTN2_PIN; btns[2].pin=BTN3_PIN;
  for(auto& b:btns) pinMode(b.pin,INPUT_PULLUP);
#if TFT_BL>=0
  ledcSetup(0,5000,8); ledcAttachPin(TFT_BL,0); ledcWrite(0,255);
#endif
  pinMode(TFT_RST,OUTPUT);digitalWrite(TFT_RST,LOW);delay(20);digitalWrite(TFT_RST,HIGH);delay(150);
  initPanels();
#if BENCH_AT_BOOT
  bench();
#endif
#if !DEMO_MODE
  obd.initBLE();                 // before the display buffers, so Bluetooth always gets its memory
#endif
  if(!spr.begin()){Serial.println("Sprite alloc failed!");while(true)delay(1000);}
  Serial.printf("Render: %d-row bands, %s buffer, SPI %d MHz. Free heap: %d bytes\n",
                Canvas::BAND,spr.dual?"double (DMA overlap)":"single",TFT_SPI_HZ/1000000,ESP.getFreeHeap());
  { Preferences p; p.begin("carcoach",true);
    uint8_t th=p.getUChar("theme",TH_GLASS), br=p.getUChar("bright",0);
    for(int i=0;i<3;i++){ char k[4]={'p','g',(char)('0'+i),0}; uint8_t v=p.getUChar(k,0); page[i]=v<DISPLAYS[i].n?v:0; }
    p.end();
    theme=th<TH_COUNT?th:TH_GLASS; brightIdx=br<NBRIGHT?br:0;
    Serial.printf("Style: %s, brightness %d%%\n",STYLES[theme]->name,BRIGHT_PCT[brightIdx]);
  }
  tel.load();
  carData=tel.d;
  applyBrightness(BRIGHT_PCT[brightIdx]);
#if COLOR_TEST
  colorTest();
#endif
  bootAnimation();
  dataMutex=xSemaphoreCreateMutex();
  xTaskCreatePinnedToCore(displayTask,"display",12288,nullptr,1,nullptr,1);
  xTaskCreatePinnedToCore(buttonTask,"buttons",4096,nullptr,2,nullptr,1);
#if !DEMO_MODE
  xTaskCreatePinnedToCore(obdTask,"obd",20480,nullptr,1,nullptr,0);  // BLE needs large stack
#endif
}
void loop(){
  esp_task_wdt_delete(xTaskGetCurrentTaskHandle());  // unsubscribe loop task — we use FreeRTOS tasks
  vTaskDelay(portMAX_DELAY);
}
