#pragma once
// Host stubs for Arduino / ESP32 / FreeRTOS — enough to run CarCoach logic on a Mac.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <cctype>
#include <string>
#include <map>
#include <vector>
#include <algorithm>
using std::min; using std::max;
#define DEG_TO_RAD 0.017453292519943295f
#define constrain(x,a,b) ((x)<(a)?(a):((x)>(b)?(b):(x)))
extern uint32_t g_fakeMillis;
inline uint32_t millis(){ return g_fakeMillis; }
inline void delay(uint32_t ms){ g_fakeMillis+=ms; }
inline uint32_t micros(){ return g_fakeMillis*1000u; }
extern int g_pin[64];
inline int digitalRead(int p){ return g_pin[p&63]; }
inline void pinMode(int,int){} inline void digitalWrite(int,int){}
#define INPUT_PULLUP 0
#define OUTPUT 1
#define LOW 0
#define HIGH 1
// FreeRTOS
typedef void* SemaphoreHandle_t; typedef void* TaskHandle_t; typedef int portMUX_TYPE;
#define portMUX_INITIALIZER_UNLOCKED 0
#define portENTER_CRITICAL(x) do{}while(0)
#define portEXIT_CRITICAL(x) do{}while(0)
#define portMAX_DELAY 0xFFFFFFFF
#define pdMS_TO_TICKS(x) (x)
inline void vTaskDelay(uint32_t t){ g_fakeMillis+=t; }
inline SemaphoreHandle_t xSemaphoreCreateMutex(){ return (void*)1; }
inline int xSemaphoreTake(SemaphoreHandle_t,uint32_t){ return 1; }
inline int xSemaphoreGive(SemaphoreHandle_t){ return 1; }
inline TaskHandle_t xTaskGetCurrentTaskHandle(){ return nullptr; }
inline int xTaskCreatePinnedToCore(void(*)(void*),const char*,int,void*,int,void*,int){ return 1; }
inline void esp_task_wdt_delete(TaskHandle_t){}
#define WRITE_PERI_REG(a,b) do{}while(0)
#define RTC_CNTL_BROWN_OUT_REG 0
inline void ledcSetup(int,int,int){} inline void ledcAttachPin(int,int){} inline void ledcWrite(int,int){}
struct EspStub { uint32_t getFreeHeap(){ return 180000; } uint32_t getMinFreeHeap(){ return 150000; } };
static EspStub ESP;
extern bool g_quiet;
struct SerialStub {
  void begin(int){}
  template<class... A> void printf(const char* f,A... a){ if(!g_quiet) ::printf(f,a...); }
  void println(const char* s=""){ if(!g_quiet) puts(s); }
  void print(const char* s){ if(!g_quiet) fputs(s,stdout); }
};
static SerialStub Serial;

class String {
  std::string s;
public:
  String(){} String(const char* c):s(c?c:""){} String(const std::string& x):s(x){}
  String(char c):s(1,c){} String(int v):s(std::to_string(v)){} String(unsigned v):s(std::to_string(v)){}
  String(long v):s(std::to_string(v)){} String(unsigned long v):s(std::to_string(v)){}
  unsigned length() const { return (unsigned)s.size(); }
  const char* c_str() const { return s.c_str(); }
  operator const char*() const { return s.c_str(); }
  char operator[](unsigned i) const { return i<s.size()?s[i]:0; }
  char operator[](int i) const { return i>=0&&(size_t)i<s.size()?s[i]:0; }
  String& operator+=(const String& o){ s+=o.s; return *this; }
  String& operator+=(const char* o){ s+=o; return *this; }
  String& operator+=(char c){ s+=c; return *this; }
  friend String operator+(const String& a,const String& b){ return String(a.s+b.s); }
  friend String operator+(const String& a,const char* b){ return String(a.s+b); }
  friend String operator+(const String& a,int b){ return String(a.s+std::to_string(b)); }
  friend String operator+(const String& a,char b){ return String(a.s+b); }
  bool operator==(const String& o) const { return s==o.s; }
  bool operator==(const char* o) const { return s==o; }
  int indexOf(const char* t,unsigned from=0) const { size_t p=s.find(t,from); return p==std::string::npos?-1:(int)p; }
  int indexOf(char c,unsigned from=0) const { size_t p=s.find(c,from); return p==std::string::npos?-1:(int)p; }
  String substring(unsigned a) const { return a>=s.size()?String():String(s.substr(a)); }
  String substring(unsigned a,unsigned b) const { if(a>=s.size()||b<=a) return String(); return String(s.substr(a,b-a)); }
  void replace(const char* a,const char* b){ std::string f(a),t(b); if(f.empty()) return; size_t p=0; while((p=s.find(f,p))!=std::string::npos){ s.replace(p,f.size(),t); p+=t.size(); } }
  void toUpperCase(){ for(auto& c:s) c=toupper(c); }
  void toLowerCase(){ for(auto& c:s) c=tolower(c); }
  bool operator!=(const String& o) const { return s!=o.s; }
  void trim(){ size_t a=s.find_first_not_of(" \t\r\n"); if(a==std::string::npos){ s.clear(); return; } size_t b=s.find_last_not_of(" \t\r\n"); s=s.substr(a,b-a+1); }
  bool startsWith(const char* p) const { return s.rfind(p,0)==0; }
};

// In-memory NVS that persists across Preferences instances (and checks types like real NVS)
struct NvsEntry { char type; std::vector<uint8_t> b; };
extern std::map<std::string,NvsEntry> g_nvs;
extern int g_nvsWrites;
struct Preferences {
  std::string ns;
  bool begin(const char* n,bool){ ns=n; return true; } void end(){}
  template<class T> T get(const char* k,char ty,T d){ auto it=g_nvs.find(ns+"/"+k); if(it==g_nvs.end()||it->second.type!=ty) return d; T v; memcpy(&v,it->second.b.data(),sizeof(T)); return v; }
  template<class T> size_t put(const char* k,char ty,T v){ NvsEntry e; e.type=ty; e.b.resize(sizeof(T)); memcpy(e.b.data(),&v,sizeof(T)); g_nvs[ns+"/"+k]=e; g_nvsWrites++; return sizeof(T); }
  double getDouble(const char* k,double d=NAN){ return get<double>(k,'d',d); }
  float getFloat(const char* k,float d=NAN){ return get<float>(k,'f',d); }
  int32_t getInt(const char* k,int32_t d=0){ return get<int32_t>(k,'i',d); }
  uint8_t getUChar(const char* k,uint8_t d=0){ return get<uint8_t>(k,'u',d); }
  size_t putDouble(const char* k,double v){ return put<double>(k,'d',v); }
  size_t putFloat(const char* k,float v){ return put<float>(k,'f',v); }
  size_t putInt(const char* k,int32_t v){ return put<int32_t>(k,'i',v); }
  size_t putUChar(const char* k,uint8_t v){ return put<uint8_t>(k,'u',v); }
  String getString(const char* k,const String& d=String()){ auto it=g_nvs.find(ns+"/"+k); if(it==g_nvs.end()||it->second.type!='S') return d; return String(std::string(it->second.b.begin(),it->second.b.end()).c_str()); }
  size_t putString(const char* k,const String& v){ NvsEntry e; e.type='S'; e.b.assign(v.c_str(),v.c_str()+v.length()); g_nvs[ns+"/"+k]=e; g_nvsWrites++; return v.length(); }
};
