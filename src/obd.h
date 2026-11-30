#pragma once
#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEUtils.h>
#include <BLEClient.h>
#include <BLEScan.h>
#include <BLERemoteService.h>
#include <BLERemoteCharacteristic.h>
#include <esp_gap_ble_api.h>
#include "config.h"

#define ELM327_BT_NAME    "OBDBLE"
#define OBD_SERVICE_UUID  "0000fff0-0000-1000-8000-00805f9b34fb"
#define OBD_CHAR_UUID     "0000fff1-0000-1000-8000-00805f9b34fb"

#if OBD_DEBUG
  #define OBD_LOG(...) Serial.printf(__VA_ARGS__)
#else
  #define OBD_LOG(...) do{}while(0)
#endif

// ── Readings ─────────────────────────────────────────────────────────
enum Pid : uint8_t {
  P_RPM, P_SPEED, P_COOLANT, P_LOAD, P_THROTTLE, P_MAF, P_BATT, P_IAT,
  P_STFT, P_LTFT, P_TIMING,
  P_STATUS,    // 01: MIL, DTC count, readiness monitors
  P_FUELSYS,   // 03: open/closed loop
  P_O2S2,      // 15: downstream O2 voltage
  P_RUNTIME,   // 1F: seconds since engine start
  P_FUELLVL,   // 2F: fuel level % (most 2006 Toyotas don't support it)
  P_CLRDIST,   // 31: km since codes cleared
  P_BARO,      // 33: barometric pressure kPa
  P_WB24,      // 24: wideband lambda (voltage type)
  P_WB34,      // 34: wideband lambda (current type)
  P_CATTEMP,   // 3C: catalyst temp B1S1
  P_ABSLOAD,   // 43: absolute load %
  P_CMDEQ,     // 44: commanded equivalence ratio
  P_COUNT
};
static const uint8_t PID_CODE[P_COUNT]={
  0x0C,0x0D,0x05,0x04,0x11,0x10,0x42,0x0F,0x06,0x07,0x0E,
  0x01,0x03,0x15,0x1F,0x2F,0x31,0x33,0x24,0x34,0x3C,0x43,0x44
};
#define PBIT(p) (1UL<<(p))

class OBDReader {
public:
  float    val[P_COUNT];        // latest value (NAN until first read)
  uint32_t raw[P_COUNT];        // raw bytes A..D (for status-type PIDs)
  uint32_t at[P_COUNT];         // millis() of last successful read
  uint32_t tried[P_COUNT];      // millis() of last attempt (scheduler)
  uint8_t  fails[P_COUNT];
  uint32_t sup[3]={0,0,0};      // supported-PID bitmaps 01-20, 21-40, 41-60
  bool     supKnown=false;
  bool     connected=false;
  // Speed-ups, auto-detected per adapter/car (and switched off if they misbehave)
  bool     suffix=false;        // "010C1": adapter returns after 1 reply instead of waiting for a timeout
  bool     multi=false;         // "010C0D10": several PIDs in one request (CAN cars)

  // Link health. "noPrompt" counts commands the adapter never finished (no '>'),
  // which means the ELM327 itself is stuck — not just the car being off.
  enum Link : uint8_t { LINK_SCAN, LINK_INIT, LINK_OK, LINK_NODATA, LINK_RESET };
  volatile uint8_t link=LINK_SCAN;
  uint8_t  noPrompt=0; uint16_t recoveries=0; uint32_t lastOk=0, lastRecover=0;

  // DTCs (mode 03)
  char     dtc[8][6]; uint8_t nDtc=0; bool dtcRead=false; uint32_t dtcAt=0;

  OBDReader(){ resetValues(); }
  void resetValues(){
    for(int i=0;i<P_COUNT;i++){ val[i]=NAN; raw[i]=0; at[i]=0; tried[i]=0; fails[i]=0; }
  }

  // Start the BLE stack. Called first thing in setup() so Bluetooth gets its
  // memory before the display buffers take theirs.
  void initBLE(){
    if(_bleStarted) return;
    Serial.printf("Heap before BLE: %u\n",(unsigned)ESP.getFreeHeap());
    BLEDevice::init("CarCoach"); _bleStarted=true;
    BLEDevice::setCustomGapHandler([](esp_gap_ble_cb_event_t ev,esp_ble_gap_cb_param_t* prm){
      if(ev==ESP_GAP_BLE_UPDATE_CONN_PARAMS_EVT)
        Serial.printf("BLE connection interval now %.1f ms (status %d)\n",prm->update_conn_params.conn_int*1.25f,prm->update_conn_params.status);
    });
    Serial.printf("Heap after BLE:  %u\n",(unsigned)ESP.getFreeHeap());
  }
  bool begin(){
    Serial.println(); Serial.println("===== BLE OBD START =====");
    Serial.printf("Looking for BLE OBD device named: %s\n",ELM327_BT_NAME);
    initBLE();
    link=LINK_SCAN;
    if(!_findDevice()){Serial.println("BLE scan failed.");connected=false;return false;}
    Serial.printf("Found BLE OBD device at: %s\n",_addr.c_str());
    if(!_connect()){Serial.println("BLE connect failed.");connected=false;return false;}
    Serial.println("BLE connected. Initialising ELM327...");
    link=LINK_INIT;
    connected=_init();
    noPrompt=0;
    if(connected){
      for(int i=0;i<P_COUNT;i++){ fails[i]=0; tried[i]=0; }
      _detectSupported();
      _detectFast();
      link=LINK_OK; lastOk=millis();
      Serial.println("ELM327 init OK.");Serial.println("===== BLE OBD READY =====");
    }
    else Serial.println("ELM327 init failed.");
    return connected;
  }

  bool supports(uint8_t pid) const {
    if(pid==0||pid>0x60) return false;
    if(!supKnown) return true;
    int idx=(pid-1)/32, bit=31-((pid-1)%32);
    return (sup[idx]>>bit)&1;
  }
  // A reading that keeps failing while the car IS answering other requests is
  // parked, but retried every 30 s. Failures while the car is silent (ignition
  // off) don't count — otherwise everything would be parked by the time you start it.
  bool usable(Pid p) const {
    if(!supports(PID_CODE[p])) return false;
    if(p==P_RPM||p==P_SPEED) return true;
    return fails[p]<6||millis()-tried[p]>30000;
  }
  bool fastProbed=false;
  // Called when the car first answers: (re)detect supported PIDs and fast modes
  // if that couldn't be done at connect time because the car was off.
  void carAwake(){
    if(!supKnown) _detectSupported();
    if(!fastProbed) _detectFast();
  }
  bool fresh(Pid p,uint32_t maxAge) const { return at[p] && millis()-at[p]<maxAge; }

  // Read one reading now. Returns true on success.
  bool read(Pid p){
    tried[p]=millis();
    float v; uint32_t r;
    if(_readPID(PID_CODE[p],v,r)){
      uint32_t t=millis();
      if(p==P_RPM&&at[p]&&t-at[p]<5000){ statRpmN++; statRpmMs+=t-at[p]; }
      val[p]=v; raw[p]=r; at[p]=t; fails[p]=0; lastOk=at[p]; link=LINK_OK; return true;
    }
    bool carTalking=lastOk&&millis()-lastOk<3000;
    if(carTalking){ statFail++; if(fails[p]<255) fails[p]++; }
    return false;
  }

  // Read several fixed-length PIDs in one request (only when multi==true).
  // Returns how many were read; any PID missing from the reply is retried singly.
  int readMulti(const Pid* ps,int n){
    char cmd[24]="01"; int len=2;
    for(int i=0;i<n;i++){ snprintf(cmd+len,sizeof(cmd)-len,"%02X",PID_CODE[ps[i]]); len+=2; tried[ps[i]]=millis(); }
    snprintf(cmd+len,sizeof(cmd)-len,"%s\r",suffix?"1":""); 
    String r=_cmd(cmd,300,true);
    uint32_t now=millis(); int got=0;
    String d=_joinFrames(r);
    int i=d.indexOf("41");
    bool seen[P_COUNT]={false};
    if(i>=0){
      int pos=i+2;
      while(pos+2<=(int)d.length()){
        int pid=(int)strtol(d.substring(pos,pos+2).c_str(),nullptr,16); int nb=_dataLen(pid);
        if(nb<=0||pos+2+nb*2>(int)d.length()) break;
        String one=String("41")+d.substring(pos,pos+2+nb*2);
        bool ok=false; uint32_t rw=0; float v=_parse((uint8_t)pid,one,ok,rw);
        for(int k=0;k<n;k++) if(PID_CODE[ps[k]]==pid&&ok&&!seen[ps[k]]){ seen[ps[k]]=true; val[ps[k]]=v; raw[ps[k]]=rw; at[ps[k]]=now; fails[ps[k]]=0; got++; }
        pos+=2+nb*2;
      }
    }
    if(got){ lastOk=now; link=LINK_OK; multiMiss=0; }
    else if(r.length()&&r.indexOf("NO DATA")<0&&++multiMiss>=3){ multi=false; Serial.println("Multi-PID requests stopped working — disabled"); }
    for(int k=0;k<n;k++) if(!seen[ps[k]]&&connected) got+=read(ps[k]);
    return got;
  }

  // request timing (reset by logStatus)
  uint32_t statReq=0, statReqMs=0, statReqMax=0, statRpmN=0, statRpmMs=0, statT0=0, statFail=0;
  // One-line health report (printed every 10 s by obdTask)
  void logStatus(){
    static const char* L[]={"scanning","init","ok","car silent","resetting"};
    uint32_t span=millis()-statT0; statT0=millis();
    if(statReq&&span) Serial.printf("[obd] %.1f requests/s, %lu ms each (max %lu) | RPM refreshed every %lu ms | %lu failed reads\n",
      statReq*1000.0f/span,(unsigned long)(statReqMs/statReq),(unsigned long)statReqMax,(unsigned long)(statRpmN?statRpmMs/statRpmN:0),(unsigned long)statFail);
    statReq=statReqMs=statReqMax=statRpmN=statRpmMs=statFail=0;
    Serial.printf("[obd] link %s | fast: suffix %s multi %s | pids %s | no-prompt %u | resets %u | rpm %s (age %lu ms) | last reply: '%s'\n",
      L[link<5?link:0],suffix?"on":"off",multi?"on":"off",supKnown?"known":"unknown",noPrompt,recoveries,
      isnan(val[P_RPM])?"--":String((int)val[P_RPM]).c_str(),at[P_RPM]?(unsigned long)(millis()-at[P_RPM]):0UL,_lastReply.c_str());
  }

  // True when the adapter has stopped completing commands (needs a reset)
  bool wedged() const { return connected&&noPrompt>=6; }
  // Software "unplug": reset the ELM327 and re-run init. If that fails, or it
  // keeps happening, drop the BLE link so begin() reconnects from scratch.
  bool recover(){
    uint32_t now=millis();
    bool repeat=lastRecover&&now-lastRecover<60000;
    lastRecover=now; recoveries++; link=LINK_RESET;
    Serial.printf("ELM327 stopped answering — resetting adapter (#%u)\n",recoveries);
    _waitPrompt(1500);
    if(!repeat&&_client&&_client->isConnected()&&_init()){
      noPrompt=0; link=LINK_OK; lastOk=millis(); return true;
    }
    Serial.println("Reset failed — reconnecting Bluetooth");
    if(_client&&_client->isConnected()) _client->disconnect();
    connected=false; return false;
  }
  // Car silent (ignition off) but adapter answering normally
  void markNoData(){ if(link==LINK_OK&&lastOk&&millis()-lastOk>4000) link=LINK_NODATA; }

  // Mode 03: stored trouble codes
  int readDTCs(){
    String r=_cmd("03\r",1500,true);
    if(!connected) return -1;
    nDtc=0;
    if(r.indexOf("NO DATA")>=0||r.indexOf("43")<0){ dtcRead=true; dtcAt=millis(); return 0; }
    // Split into lines; strip CAN multi-frame prefixes ("0:", "1:") and length lines ("00A")
    String stream; bool can=false; int start=0;
    while(start<(int)r.length()){
      int e=r.indexOf('\r',start); if(e<0) e=r.length();
      String ln=r.substring(start,e); start=e+1;
      ln.replace(" ",""); ln.toUpperCase(); ln.trim();
      if(!ln.length()) continue;
      if(ln.length()>=2&&ln[1]==':'){ ln=ln.substring(2); can=true; }
      else if(ln.length()==3) { can=true; continue; }
      if(ln.startsWith("43")&&!can){
        String d=ln.substring(2);
        if(d.length()%4==2) can=true;               // odd byte count → CAN (count byte first)
        if(can) stream+=ln; else _decodeDTCs(d);
      } else stream+=ln;
    }
    if(can){
      int i=stream.indexOf("43");
      if(i>=0){ String d=stream.substring(i+4); _decodeDTCs(d); }   // skip "43" + count byte
    }
    dtcRead=true; dtcAt=millis();
    Serial.printf("DTCs: %d\n",nDtc);
    return nDtc;
  }
  // Mode 04: clear trouble codes and turn off the check-engine light
  bool clearDTCs(){
    String r=_cmd("04\r",3000,true);
    bool ok=r.indexOf("44")>=0;
    Serial.printf("Clear DTCs: %s\n",ok?"OK":r.c_str());
    if(ok){ nDtc=0; dtcRead=true; }
    return ok;
  }

  void probePIDs(){
    Serial.println("\n===== PID PROBE =====");
    for(int p=0;p<P_COUNT;p++){
      bool ok=read((Pid)p);
      Serial.printf("  %s 0x%02X  sup=%d  val=%.2f\n",ok?"OK":"NO",PID_CODE[p],supports(PID_CODE[p]),val[p]);
      delay(100);
    }
    Serial.println("===== PROBE DONE =====\n");
  }

private:
  BLEClient* _client=nullptr;
  BLERemoteCharacteristic* _writeChar=nullptr;
  BLERemoteCharacteristic* _notifyChar=nullptr;
  String _addr,_warmup;
  uint8_t multiMiss=0, suffixMiss=0, _connFails=0;
  String _lastReply;
  static int _dataLen(int pid){
    switch(pid){ case 0x04: case 0x05: case 0x0D: case 0x0E: case 0x0F: case 0x11: case 0x33: return 1;
                 case 0x0C: case 0x10: case 0x1F: case 0x31: case 0x3C: case 0x42: case 0x43: case 0x44: return 2;
                 default: return 0; }
  }
  // Strip CAN multi-frame decorations ("00A", "0:", "1:") and join lines
  static String _joinFrames(const String& r){
    String out; int start=0;
    while(start<(int)r.length()){
      int e=r.indexOf('\r',start); if(e<0) e=r.length();
      String ln=r.substring(start,e); start=e+1;
      ln.replace(" ",""); ln.toUpperCase(); ln.trim();
      if(!ln.length()||ln.indexOf("SEARCHING")>=0) continue;
      if(ln.length()>=2&&ln[1]==':') ln=ln.substring(2);
      else if(ln.length()==3) continue;
      out+=ln;
    }
    return out;
  }
  void _detectFast(){
    suffix=false; multi=false; multiMiss=suffixMiss=0;
    if(!OBD_FAST_MODES){ fastProbed=true; Serial.println("Fast polling: disabled in config"); return; }
    float v; uint32_t r;
    // response-count suffix: must give the same answer as the plain request
    String a=_cmd("010C1\r",500);
    bool okA=false; _parse(0x0C,a,okA,r);
    suffix=okA&&a.indexOf("?")<0;
    if(!okA){ String p=_cmd("010C\r",500); bool okP=false; _parse(0x0C,p,okP,r); fastProbed=okP; if(!okP){ Serial.println("Fast polling: car not answering yet"); return; } }
    fastProbed=true;
    // multi-PID: only if both PIDs come back in one reply
    if(supports(0x0D)){
      String m=_cmd(suffix?"010C0D1\r":"010C0D\r",500,true);
      String d=_joinFrames(m);
      int i=d.indexOf("41");
      multi=i>=0&&d.indexOf("0C",i+2)==i+2&&d.length()>=(unsigned)(i+12)&&d.substring(i+8,i+10)=="0D";
    }
    (void)v;
    Serial.printf("Fast polling: count suffix %s, multi-PID %s\n",suffix?"on":"off",multi?"on":"off");
  }
  bool _bleStarted=false;
  // Receive buffer filled from the BLE callback task. Fixed size + spinlock:
  // the old String was resized from two tasks at once with no lock, which can
  // corrupt the heap, and it had no size limit.
  static const int RXN=1024;
  char _rxb[RXN]; volatile int _rxn=0; volatile bool _gotPrompt=false;
  portMUX_TYPE _mux=portMUX_INITIALIZER_UNLOCKED;
  static OBDReader* _active;

  static void notifyCallback(BLERemoteCharacteristic*,uint8_t* data,size_t length,bool){
    OBDReader* o=_active; if(!o) return;
    portENTER_CRITICAL(&o->_mux);
    for(size_t i=0;i<length;i++){
      char c=(char)data[i];
      if(c=='>') o->_gotPrompt=true;
      if(o->_rxn<RXN-1) o->_rxb[o->_rxn++]=c;
    }
    portEXIT_CRITICAL(&o->_mux);
  }
  void _rxClear(){ portENTER_CRITICAL(&_mux); _rxn=0; _gotPrompt=false; portEXIT_CRITICAL(&_mux); }
  String _rxTake(){
    char tmp[RXN]; int n;
    portENTER_CRITICAL(&_mux); n=_rxn; memcpy(tmp,_rxb,n); portEXIT_CRITICAL(&_mux);
    tmp[n]=0; return String(tmp);
  }
  // Wait for the adapter to finish whatever it's doing. Sending a new command
  // while it's busy makes it abort ("STOPPED"), and cheap clones can lock up.
  bool _waitPrompt(uint32_t ms){
    uint32_t t0=millis(); while(!_gotPrompt&&millis()-t0<ms) delay(5); return _gotPrompt;
  }

  bool _findDevice(){
    class ScanCb:public BLEAdvertisedDeviceCallbacks{
    public:
      String* dest;bool found=false;
      void onResult(BLEAdvertisedDevice d)override{
        if(!found&&d.haveName()&&String(d.getName().c_str())==ELM327_BT_NAME){
          *dest=String(d.getAddress().toString().c_str());found=true;BLEDevice::getScan()->stop();
        }
      }
    };
    // static: the BLE stack can deliver a late advertisement after start()
    // returns, so the callback object must outlive this function
    static ScanCb cb; cb.dest=&_addr; cb.found=false;
    BLEScan* scan=BLEDevice::getScan();
    scan->setAdvertisedDeviceCallbacks(&cb,false);
    scan->setActiveScan(true);scan->setInterval(100);scan->setWindow(99);
    Serial.println("Scanning for OBDBLE...");
    scan->start(6,false);scan->clearResults();
    if(cb.found)Serial.printf("Found at %s\n",_addr.c_str());
    else         Serial.println("OBDBLE not found.");
    return cb.found;
  }

  bool _connect(){
    _active=this;
    // Reuse one client: creating a new one on every reconnect leaked memory
    // (falls back to a fresh client if the reused one keeps failing to connect)
    if(!_client||_connFails>=3){ _client=BLEDevice::createClient(); _connFails=0; }
    else if(_client->isConnected()) _client->disconnect();
    Serial.printf("Connecting to %s...\n",_addr.c_str());
    if(!_client->connect(BLEAddress(_addr.c_str()))){Serial.println("client->connect() failed.");_connFails++;return false;}
    _connFails=0;
    Serial.println("Connected. Locating OBD service...");
    _writeChar=nullptr;_notifyChar=nullptr;
    BLERemoteService* svc=_client->getService(BLEUUID(OBD_SERVICE_UUID));
    if(!svc){Serial.println("OBD service (FFF0) not found.");return false;}
    BLERemoteCharacteristic* ch=svc->getCharacteristic(BLEUUID(OBD_CHAR_UUID));
    if(!ch){Serial.println("OBD characteristic (FFF1) not found.");return false;}
    if(!ch->canWrite()&&!ch->canWriteNoResponse()){Serial.println("FFF1 is not writable.");return false;}
    if(!ch->canNotify()){Serial.println("FFF1 does not support notify.");return false;}
    _writeChar=_notifyChar=ch;
    Serial.println("Using FFF1 for write + notify.");
    _notifyChar->registerForNotify(notifyCallback);
    // Ask the adapter for the shortest BLE connection interval (7.5-15 ms): every request and every
    // reply waits for the next connection event, so this cuts dead time off each one.
    { esp_ble_conn_update_params_t cp={}; BLEAddress a(_addr.c_str()); memcpy(cp.bda,*a.getNative(),6);
      cp.min_int=6; cp.max_int=12; cp.latency=0; cp.timeout=400;
      esp_err_t e=esp_ble_gap_update_conn_params(&cp); Serial.printf("BLE fast connection interval: %s\n",e==ESP_OK?"requested":"refused"); }
    delay(300);return true;
  }

  bool _init(){
    struct Cmd{const char* txt;uint32_t ms;};
    Cmd cmds[]={{"ATZ\r",2500},{"ATE0\r",800},{"ATL0\r",800},{"ATS0\r",800},{"ATH0\r",800},{"ATSP0\r",1500}};
    for(auto& c:cmds){
      String r=_cmd(c.txt,c.ms);
      if(r.length()==0&&strcmp(c.txt,"ATZ\r")!=0){
        Serial.print("ELM init command failed: ");Serial.println(c.txt);return false;
      }
    }
    // Warm-up query: let ATSP0 finish SEARCHING before polling starts (up to 10s).
    // Its answer is also the 01-20 supported-PID bitmap.
    Serial.println("Waiting for protocol detection...");
    _rxClear();
    _writeChar->writeValue((uint8_t*)"0100\r",5,false);
    _waitPrompt(10000);
    _warmup=_rxTake();
    _rxClear();
    Serial.println("Protocol detection done.");
    // Reply timeout: the default 200 ms is spent after EVERY reply when the adapter ignores the
    // "1 reply" hint. K-line/CAN ECUs answer within 50 ms, so ~100 ms is safe and halves each request.
    { String a=_cmd("ATAT1\r",500); String b=_cmd("ATST" ELM_TIMEOUT "\r",500);
      String p=_cmd("ATDPN\r",500); Serial.printf("Reply timeout ATST%s: %s | protocol %s\n",ELM_TIMEOUT,b.c_str(),p.c_str()); }

    return true;
  }

  // OR together every "41 xx AABBCCDD" line (multiple ECUs may answer)
  uint32_t _bitmap(const String& resp,uint8_t pid){
    String s=resp; s.toUpperCase(); s.replace(" ",""); s.replace("\n","\r");
    char hdr[5]; snprintf(hdr,sizeof(hdr),"41%02X",pid);
    uint32_t m=0; int from=0;
    while(true){
      int i=s.indexOf(hdr,from); if(i<0) break;
      String h=s.substring(i+4,i+12);
      if(h.length()==8) m|=(uint32_t)strtoul(h.c_str(),nullptr,16);
      from=i+12;
    }
    return m;
  }
  void _detectSupported(){
    sup[0]=_bitmap(_warmup,0x00);
    if(!sup[0]) sup[0]=_bitmap(_cmd("0100\r",1500,true),0x00);
    sup[1]=(sup[0]&1)?_bitmap(_cmd("0120\r",1500,true),0x20):0;
    sup[2]=(sup[1]&1)?_bitmap(_cmd("0140\r",1500,true),0x40):0;
    supKnown=sup[0]!=0;     // if the car didn't answer, try everything
    Serial.printf("Supported PIDs: %08X %08X %08X (%s)\n",sup[0],sup[1],sup[2],supKnown?"known":"unknown");
  }

  bool _readPID(uint8_t pid,float& out,uint32_t& rawOut){
    char buf[10];snprintf(buf,sizeof(buf),"01%02X%s\r",pid,suffix?"1":"");
    String resp=_cmd(buf,250,true);
    { String t=resp; t.replace("\r"," "); t.trim(); _lastReply=t.substring(0,40); }
    if(!resp.length())return false;
    if(resp.indexOf("NO DATA")>=0||resp.indexOf("UNABLE")>=0||
       resp.indexOf("STOPPED")>=0||resp.indexOf("?")>=0)return false;
    bool ok=false;float parsed=_parseStrict(pid,resp,ok,rawOut);
    if(suffix){
      // the adapter accepted "...1" at connect but answers other requests badly: stop using it
      bool junk=!ok&&resp.length()&&resp.indexOf("NO DATA")<0&&resp.indexOf("SEARCHING")<0&&resp.indexOf("UNABLE")<0;
      if(ok) suffixMiss=0; else if(junk&&++suffixMiss>=3){ suffix=false; Serial.println("Count suffix misbehaving — disabled"); }
    }
    if(!ok){ OBD_LOG("Parse failed for PID %02X resp: %s\n",pid,resp.c_str()); return false; }
    out=parsed;return true;
  }

  String _cmd(const char* txt,uint32_t timeout_ms,bool keepLines=false){
    if(!_client||!_client->isConnected()||!_writeChar){connected=false;return "";}
    uint32_t t0=millis();
    _rxClear();
    OBD_LOG("CMD: %s",txt);
    _writeChar->writeValue((uint8_t*)txt,strlen(txt),false);
    bool done=_waitPrompt(timeout_ms);
    if(!done) done=_waitPrompt(600);          // late answer: let it finish rather than interrupt it
    if(!done){                                // still busy? if it's searching for the car's protocol, that's not a hang
      portENTER_CRITICAL(&_mux); bool searching=_rxn>=6&&memmem(_rxb,_rxn,"SEARCH",6)!=nullptr; portEXIT_CRITICAL(&_mux);
      if(searching) done=_waitPrompt(8000);
    }
    if(done) noPrompt=0; else if(noPrompt<255) noPrompt++;
    String r=_rxTake();
    if(r.indexOf("BUFFER FULL")>=0&&noPrompt<255) noPrompt+=3;
    if(!keepLines){ r.replace("\r",""); r.replace("\n",""); }
    r.replace(">",""); r.trim();
    OBD_LOG("RESP: %s\n",r.c_str());
    uint32_t dt=millis()-t0; statReq++; statReqMs+=dt; if(dt>statReqMax) statReqMax=dt;
    return r;
  }

  String _cleanHex(String resp){
    resp.toUpperCase();resp.replace(" ","");resp.replace("\r","");resp.replace("\n","");
    resp.replace(">","");resp.replace("SEARCHING...","");resp.replace("SEARCHING","");
    resp.trim();return resp;
  }

  void _decodeDTCs(const String& d){
    static const char L[4]={'P','C','B','U'};
    for(int i=0;i+4<=(int)d.length()&&nDtc<8;i+=4){
      uint16_t v=(uint16_t)strtoul(d.substring(i,i+4).c_str(),nullptr,16);
      if(!v) continue;
      snprintf(dtc[nDtc],6,"%c%d%X%X%X",L[v>>14],(v>>12)&3,(v>>8)&15,(v>>4)&15,v&15);
      nDtc++;
    }
  }

  // Data bytes each PID must carry
  static int _fullLen(uint8_t pid){
    switch(pid){ case 0x01: case 0x24: case 0x34: return 4;
                 case 0x03: case 0x0C: case 0x10: case 0x15: case 0x1F: case 0x31: case 0x3C: case 0x42: case 0x43: case 0x44: return 2;
                 default: return 1; }
  }
  // Accept a reply only from a line where "41 <pid>" is the first service byte
  // (optionally after an ECU address, for adapters that ignore ATH0) and every
  // data byte is present. The old parser took "41xx" anywhere in the text, so
  // the data bytes of a different reply could be read as this PID.
  float _parseStrict(uint8_t pid,const String& resp,bool& ok,uint32_t& rawOut){
    ok=false; char hdr[5]; snprintf(hdr,sizeof(hdr),"41%02X",pid);
    int need=4+2*_fullLen(pid), start=0;
    while(start<(int)resp.length()){
      int e=resp.indexOf('\r',start); if(e<0) e=resp.length();
      String ln=resp.substring(start,e); start=e+1;
      ln.replace(" ",""); ln.replace("\n",""); ln.toUpperCase(); ln.trim();
      if(ln.length()>=2&&ln[1]==':') ln=ln.substring(2);          // CAN frame prefix
      int o=ln.indexOf(hdr);
      if(o<0||(o>0&&(o>12||ln.startsWith("41")))) continue;   // a line starting with another 41xx is a different reply
      if((int)ln.length()<o+need) continue;
      bool hex=true; for(int i=0;i<o+need;i++){ char c=ln[i]; if(!isxdigit((unsigned char)c)){ hex=false; break; } }
      if(!hex) continue;
      String one=ln.substring(o,o+need);
      float v=_parse(pid,one,ok,rawOut);
      if(ok) return v;
    }
    return 0;
  }
  float _parse(uint8_t pid,String& resp,bool& ok,uint32_t& rawOut){
    ok=false;String clean=_cleanHex(resp);
    char header[8];snprintf(header,sizeof(header),"41%02X",pid);
    int idx=clean.indexOf(header);if(idx<0)return 0;
    String d=clean.substring(idx+4);
    if(d.length()<2) return 0;
    auto byte_=[&](int i)->int{
      int s=i*2;if(s+2>(int)d.length())return 0;
      return(int)strtol(d.substring(s,s+2).c_str(),nullptr,16);
    };
    int A=byte_(0),B=byte_(1),Cc=byte_(2),D=byte_(3);ok=true;
    rawOut=((uint32_t)A<<24)|((uint32_t)B<<16)|((uint32_t)Cc<<8)|D;
    switch(pid){
      case 0x01:return(float)(A&0x7F);                 // DTC count (rest in raw)
      case 0x03:return(float)A;                        // fuel system 1 status
      case 0x04:return A*100.0f/255.0f;
      case 0x05:return A-40.0f;
      case 0x06:return A/1.28f-100.0f;   // short term fuel trim %
      case 0x07:return A/1.28f-100.0f;   // long term fuel trim %
      case 0x0C:return(float)((A<<8)|B)/4.0f;
      case 0x0D:return(float)A;
      case 0x0E:return A/2.0f-64.0f;
      case 0x0F:return A-40.0f;
      case 0x10:return(float)((A<<8)|B)/100.0f;
      case 0x11:return A*100.0f/255.0f;
      case 0x15:return A/200.0f;                       // volts
      case 0x1F:return(float)((A<<8)|B);               // seconds
      case 0x24:case 0x34:case 0x44:
                return(float)((A<<8)|B)*2.0f/65536.0f; // lambda
      case 0x2F:return A*100.0f/255.0f;
      case 0x31:return(float)((A<<8)|B);               // km
      case 0x33:return(float)A;                        // kPa
      case 0x3C:return(float)((A<<8)|B)/10.0f-40.0f;   // °C
      case 0x42:return(float)(((A<<8)|B))/1000.0f;
      case 0x43:return(float)((A<<8)|B)*100.0f/255.0f;
      case 0x45:return A*100.0f/255.0f;
      default:  return(float)A;
    }
  }
};
OBDReader* OBDReader::_active=nullptr;
