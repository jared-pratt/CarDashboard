#pragma once
#include "Arduino.h"
#include "esp_gap_ble_api.h"
#include <map>
#include <vector>
#include <algorithm>
// Fake BLE + ELM327: writes go to g_elm->respond(); replies come back through the notify callback.
// The adapter's GATT layout and the devices seen in a scan are configurable (adapter discovery tests).
struct FakeChar { std::string uuid; bool notify=false, write=false, writeNR=false; };
struct FakeGatt { std::vector<std::pair<std::string,std::vector<FakeChar>>> services; };
static inline std::string fu(const char* x){ return std::string("0000")+x+"-0000-1000-8000-00805f9b34fb"; }
static inline FakeGatt gattShared(){ return {{{fu("1800"),{{fu("2a00"),false,false,false}}},{fu("fff0"),{{fu("fff1"),true,true,true}}}}}; }   // OBDBLE-style clone
struct FakeAd { std::string name, addr, svc; int rssi=-60; bool isAdapter=false; };
struct FakeElmIface {
  bool bleUp=true, advertising=true; int latencyMs=40; int clientsCreated=0;
  FakeGatt gatt=gattShared();
  std::string advName="OBDBLE", advAddr="aa:bb:cc:dd:ee:ff", advSvc; int advRssi=-60;
  std::vector<FakeAd> others;          // other devices in range (phones, headphones, a neighbour's adapter)
  std::string connectedTo; int writesWithResponse=0, writesNoResponse=0;
  virtual std::string respond(const std::string& cmd,bool& prompt)=0;
  virtual ~FakeElmIface(){}
};
extern FakeElmIface* g_elm;
static inline std::string lowerS(std::string s){ for(auto& c:s) c=tolower(c); return s; }
struct BLEUUID { std::string u; BLEUUID(const char* s=""):u(lowerS(s)){} BLEUUID(const std::string& s):u(lowerS(s)){} std::string toString() const { return u; } };
struct BLEAddress { std::string a; uint8_t nat[6]={0}; BLEAddress(const char* s=""):a(s){} std::string toString() const { return a; }
  uint8_t (*getNative())[6] { return &nat; } };
class BLERemoteCharacteristic;
typedef void (*notify_cb)(BLERemoteCharacteristic*,uint8_t*,size_t,bool);
class BLERemoteService;
class BLERemoteCharacteristic {
public:
  FakeChar fc; BLERemoteService* svc=nullptr; notify_cb cb=nullptr;
  bool canWrite(){ return fc.write; } bool canWriteNoResponse(){ return fc.writeNR; } bool canNotify(){ return fc.notify; } bool canIndicate(){ return false; }
  void registerForNotify(notify_cb c){ cb=c; }
  void writeValue(uint8_t* d,size_t n,bool response);
};
class BLERemoteService {
public:
  std::string uuid; std::map<std::string,BLERemoteCharacteristic*> chars;
  BLERemoteCharacteristic* getCharacteristic(BLEUUID u){ auto it=chars.find(u.u); return it==chars.end()?nullptr:it->second; }
  std::map<std::string,BLERemoteCharacteristic*>* getCharacteristics(){ return &chars; }
};
inline void BLERemoteCharacteristic::writeValue(uint8_t* d,size_t n,bool response){
  if(!g_elm||!g_elm->bleUp) return;
  if(response){ if(!fc.write) return; g_elm->writesWithResponse++; } else { if(!fc.writeNR) return; g_elm->writesNoResponse++; }
  std::string cmd((char*)d,n); bool prompt=true;
  std::string r=g_elm->respond(cmd,prompt);
  g_fakeMillis+=g_elm->latencyMs;
  if(prompt) r+=">";
  BLERemoteCharacteristic* out=nullptr;                     // the adapter answers on its notify characteristic
  for(auto& c:svc->chars) if(c.second->fc.notify) out=c.second;
  if(out&&out->cb&&!r.empty())                              // deliver in BLE-sized chunks like the real thing
    for(size_t i=0;i<r.size();i+=20){ std::string ch=r.substr(i,20); out->cb(out,(uint8_t*)ch.data(),ch.size(),true); }
}
class BLEClient {
public:
  bool conn=false; std::map<std::string,BLERemoteService*> svcs; const FakeGatt* built=nullptr;
  bool connect(BLEAddress a,int type=0){ (void)type; conn=g_elm&&g_elm->bleUp&&a.a==g_elm->advAddr; if(conn){ g_elm->connectedTo=a.a; build(); } return conn; }
  void build(){
    if(built==&g_elm->gatt&&!svcs.empty()) return;
    for(auto& s:svcs){ for(auto& c:s.second->chars) delete c.second; delete s.second; } svcs.clear();
    for(auto& sv:g_elm->gatt.services){ auto* s=new BLERemoteService(); s->uuid=lowerS(sv.first);
      for(auto& fc:sv.second){ auto* c=new BLERemoteCharacteristic(); c->fc=fc; c->fc.uuid=lowerS(fc.uuid); c->svc=s; s->chars[c->fc.uuid]=c; }
      svcs[s->uuid]=s; }
    built=&g_elm->gatt;
  }
  bool isConnected(){ return conn&&g_elm&&g_elm->bleUp; }
  void disconnect(){ conn=false; }
  BLERemoteService* getService(BLEUUID u){ auto it=svcs.find(u.u); return it==svcs.end()?nullptr:it->second; }
  std::map<std::string,BLERemoteService*>* getServices(){ return &svcs; }
};
class BLEAdvertisedDevice {
public:
  FakeAd ad; BLEAdvertisedDevice(const FakeAd& a=FakeAd()):ad(a){}
  bool haveName(){ return !ad.name.empty(); } std::string getName(){ return ad.name; } BLEAddress getAddress(){ return BLEAddress(ad.addr.c_str()); }
  int getServiceUUIDCount(){ return ad.svc.empty()?0:1; } BLEUUID getServiceUUID(int){ return BLEUUID(ad.svc); }
  bool haveRSSI(){ return true; } int getRSSI(){ return ad.rssi; } int getAddressType(){ return 0; }
};
class BLEAdvertisedDeviceCallbacks { public: virtual void onResult(BLEAdvertisedDevice d)=0; virtual ~BLEAdvertisedDeviceCallbacks(){} };
class BLEScan {
public:
  BLEAdvertisedDeviceCallbacks* cbs=nullptr; bool stopped=false; int seen=0;
  void setAdvertisedDeviceCallbacks(BLEAdvertisedDeviceCallbacks* c,bool){ cbs=c; }
  void setActiveScan(bool){} void setInterval(int){} void setWindow(int){}
  void start(int,bool){
    g_fakeMillis+=600; stopped=false; seen=0; if(!g_elm||!cbs) return;
    std::vector<FakeAd> ads=g_elm->others;
    if(g_elm->advertising){ FakeAd me; me.name=g_elm->advName; me.addr=g_elm->advAddr; me.svc=g_elm->advSvc; me.rssi=g_elm->advRssi; me.isAdapter=true; ads.insert(ads.begin()+std::min<size_t>(1,ads.size()),me); }
    for(auto& a:ads){ if(stopped) break; seen++; cbs->onResult(BLEAdvertisedDevice(a)); }
  }
  void stop(){ stopped=true; } void clearResults(){}
};
class BLEDevice {
public:
  static void init(const char*){}
  template<class F> static void setCustomGapHandler(F){}
  static BLEScan* getScan(){ static BLEScan s; return &s; }
  static BLEClient* createClient(){ if(g_elm) g_elm->clientsCreated++; return new BLEClient(); }
};
