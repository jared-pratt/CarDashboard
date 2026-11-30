#include "esp_gap_ble_api.h"
#pragma once
#include "Arduino.h"
// Fake BLE + ELM327: writes go to g_elm->respond(); replies come back through the notify callback.
struct FakeElmIface {
  bool bleUp=true, advertising=true; int latencyMs=40; int clientsCreated=0;
  virtual std::string respond(const std::string& cmd,bool& prompt)=0;
  virtual ~FakeElmIface(){}
};
extern FakeElmIface* g_elm;
struct BLEUUID { BLEUUID(const char*){} };
struct BLEAddress { std::string a; uint8_t nat[6]={0}; BLEAddress(const char* s=""):a(s){} std::string toString() const { return a; }
  uint8_t (*getNative())[6] { return &nat; } };
class BLERemoteCharacteristic;
typedef void (*notify_cb)(BLERemoteCharacteristic*,uint8_t*,size_t,bool);
class BLERemoteCharacteristic {
public:
  notify_cb cb=nullptr;
  bool canWrite(){ return true; } bool canWriteNoResponse(){ return true; } bool canNotify(){ return true; }
  void registerForNotify(notify_cb c){ cb=c; }
  void writeValue(uint8_t* d,size_t n,bool){
    if(!g_elm||!g_elm->bleUp) return;
    std::string cmd((char*)d,n); bool prompt=true;
    std::string r=g_elm->respond(cmd,prompt);
    g_fakeMillis+=g_elm->latencyMs;
    if(prompt) r+=">";
    if(cb&&!r.empty()){                       // deliver in BLE-sized chunks like the real thing
      for(size_t i=0;i<r.size();i+=20){ std::string ch=r.substr(i,20); cb(this,(uint8_t*)ch.data(),ch.size(),true); }
    }
  }
};
class BLERemoteService { public: BLERemoteCharacteristic ch; BLERemoteCharacteristic* getCharacteristic(BLEUUID){ return &ch; } };
class BLEClient {
public:
  bool conn=false; BLERemoteService svc;
  bool connect(BLEAddress){ conn=g_elm&&g_elm->bleUp; return conn; }
  bool isConnected(){ return conn&&g_elm&&g_elm->bleUp; }
  void disconnect(){ conn=false; }
  BLERemoteService* getService(BLEUUID){ return &svc; }
};
class BLEAdvertisedDevice {
public: bool haveName(){ return true; } std::string getName(){ return "OBDBLE"; } BLEAddress getAddress(){ return BLEAddress("aa:bb:cc:dd:ee:ff"); }
};
class BLEAdvertisedDeviceCallbacks { public: virtual void onResult(BLEAdvertisedDevice d)=0; virtual ~BLEAdvertisedDeviceCallbacks(){} };
class BLEScan {
public:
  BLEAdvertisedDeviceCallbacks* cbs=nullptr;
  void setAdvertisedDeviceCallbacks(BLEAdvertisedDeviceCallbacks* c,bool){ cbs=c; }
  void setActiveScan(bool){} void setInterval(int){} void setWindow(int){}
  void start(int,bool){ g_fakeMillis+=600; if(g_elm&&g_elm->advertising&&cbs) cbs->onResult(BLEAdvertisedDevice()); }
  void stop(){} void clearResults(){}
};
class BLEDevice {
public:
  static void init(const char*){}
  template<class F> static void setCustomGapHandler(F){}
  static BLEScan* getScan(){ static BLEScan s; return &s; }
  static BLEClient* createClient(){ if(g_elm) g_elm->clientsCreated++; return new BLEClient(); }
};
