#pragma once
// ─────────────────────────────────────────────────────────────────────
//  Shared UI vocabulary. Screens describe *what* to show (GaugeSpec or
//  InfoSpec); each style decides *how* it looks. Included from main.cpp
//  after the globals (spr, frameMs, curDisp, curPage, curPages).
//  Renderers run once per 120-px band, so anything stateful must only
//  update on spr.firstBand().
// ─────────────────────────────────────────────────────────────────────

// ── Units (config.h: UNITS_METRIC, TEMP_FAHRENHEIT) ──────────────────
static inline float uSpeed(float kph){ return UNITS_METRIC?kph:kph*KPH2MPH; }
static inline float uSpeedMph(float mph){ return UNITS_METRIC?mph/KPH2MPH:mph; }
static inline double uDist(double mi){ return UNITS_METRIC?mi/KPH2MPH:mi; }
static inline float uVol(float gal){ return UNITS_METRIC?gal*3.78541f:gal; }
static inline float uTemp(float c){ return TEMP_FAHRENHEIT?c*1.8f+32.0f:c; }
static inline float uEcon(float mpg){ return UNITS_METRIC?(mpg>0.1f?235.215f/mpg:NAN):mpg; }   // mpg or L/100 km
static const char* const U_SPEED     =UNITS_METRIC?"km/h":"mph";
static const char* const U_SPEED_CAP =UNITS_METRIC?"KM/H":"MPH";
static const char* const U_DIST      =UNITS_METRIC?" km":" mi";
static const char* const U_DIST_WORD =UNITS_METRIC?"km":"miles";
static const char* const U_VOL       =UNITS_METRIC?" L":" gal";
static const char* const U_ECON      =UNITS_METRIC?"L/100 km":"mpg";
static const char* const U_TEMP      =TEMP_FAHRENHEIT?"F":"C";
static const char* const U_TEMP_WORD =TEMP_FAHRENHEIT?"fahrenheit":"celsius";
static const float SPEED_FULL=UNITS_METRIC?200.0f:120.0f;   // speedometer full scale
// economy gauges keep their mpg arc (longer = better); in L/100 km the mpg dial numbers are hidden
static const char* const NO_LABELS[]={"","","","","","","","","","",""};

enum Tone : uint8_t { T_NORM, T_DIM, T_GOOD, T_WARN, T_BAD, T_ACCENT };

struct GaugeSpec {
  float val=0, mn=0, mx=100;
  bool  valid=true;            // false → hero shows "--", arc/needle at rest
  bool  centerZero=false;      // arc grows from the middle (fuel trim, g-force)
  int   ticks=5;               // number of dial divisions
  float tickDiv=1;             // dial label = value / tickDiv
  const char* const* labels=nullptr;  // optional custom dial labels (ticks+1)
  int   minorPer=5;            // minor ticks per major division
  float warnFrac=2, dangerFrac=2;     // amber / red zone start (fraction); >1 = none
  bool  lowZones=false;        // zones at the low end instead: red below dangerFrac, amber below warnFrac
  uint32_t stops[3]={0,0,0};   // arc gradient (start/mid/end)
  uint32_t solid=0;            // if non-zero, single arc colour instead of gradient
  uint32_t mood[2]={0,0};      // background colours (glass)
  const char* title="";        // short caps title: "RPM"
  const char* nice=nullptr;    // friendly title: "Engine speed" (sketch style)
  String hero; bool heroDegree=false; Tone heroTone=T_NORM;
  const char* unit="";
  String sub; Tone subTone=T_NORM;
  const char* hint=nullptr;
  float pct() const { return valid?clamp01((val-mn)/(mx-mn)):(centerZero?0.5f:0.0f); }
};

struct InfoRow { String label, value; Tone tone=T_NORM; };
struct InfoSpec {
  const char* title=""; const char* nice=nullptr;
  String hero; const char* unit=""; bool heroDegree=false; Tone heroTone=T_NORM;
  InfoRow rows[6]; int n=0;
  const char* hint=nullptr;
  uint32_t mood[2]={0,0};
  void add(const String& l,const String& v,Tone t=T_NORM){ if(n<6){ rows[n].label=l; rows[n].value=v; rows[n].tone=t; n++; } }
};

struct StyleOps {
  const char* name;
  void (*gauge)(const GaugeSpec&);
  void (*info)(const InfoSpec&);
  void (*speed)(const CarData&);              // nullptr → speed gauge
  void (*shift)(const CarData&);              // nullptr → generic H-pattern
  void (*odometer)(const CarData&);           // nullptr → info screen
  void (*toast)(const char* title,const String& detail,float level);  // level<0: no bar
  void (*alert)(const char* line1,const String& line2);
  void (*chip)(const char* text);             // small status pill near the top
  uint32_t flash;                             // shift-light colour
};

// ── Formatting helpers ───────────────────────────────────────────────
static float lerpTo(float cur,float target,float k){ return cur+(target-cur)*k; }
static String fmtThousands(long v){
  char raw[16]; snprintf(raw,sizeof(raw),"%ld",v);
  String out; int n=strlen(raw);
  for(int i=0;i<n;i++){ out+=raw[i]; int left=n-1-i; if(left>0&&left%3==0) out+=','; }
  return out;
}
static const char* ordinal(int g){
  static const char* o[]={"Neutral","1st","2nd","3rd","4th","5th","6th"};
  if(!TRANSMISSION_MANUAL) return "";              // automatics: no gear shown
  return (g>=0&&g<=6)?o[g]:"--";
}
static String fmtF(float v,int dec,const char* suffix=""){
  if(isnan(v)) return String("--");
  char b[24]; snprintf(b,sizeof(b),"%.*f%s",dec,v,suffix); return String(b);
}
static String fmtDur(uint32_t ms){
  uint32_t s=ms/1000; char b[16];
  if(s>=3600) snprintf(b,sizeof(b),"%u:%02u:%02u",s/3600,(s/60)%60,s%60);
  else        snprintf(b,sizeof(b),"%u:%02u",s/60,s%60);
  return String(b);
}

// ── Low-res background grid (31x31 samples, bilinear upscaled, dithered)
static uint8_t g_grid[31][31][3];
template<class F> static void bgGridCompute(F&& fn){
  for(int i=0;i<31;i++) for(int j=0;j<31;j++){
    uint32_t c=fn(j*8,i*8);
    g_grid[i][j][0]=cR(c); g_grid[i][j][1]=cG(c); g_grid[i][j][2]=cB(c);
  }
}
// grain: per-pixel noise amplitude (0 = none) for paper textures
static int8_t g_grain[256]; static bool g_grainInit=false;
static inline void grainInit(){ if(!g_grainInit){ for(int i=0;i<256;i++) g_grain[i]=(int8_t)((int)(hash2(i&15,i>>4)&31)-16); g_grainInit=true; } }
static inline int grainAt(int x,int y){ return g_grain[((y&15)<<4)|(x&15)]; }     // -16..15, a 16x16 random tile
static void bgGridDraw(int grain=0){
  uint32_t t0_=micros();
  grainInit();
  for(int y=spr.oy;y<spr.oy+Canvas::BAND;y++){
    uint16_t* r=spr.row(y);
    float dyc=y-119.5f, hc=14400.0f-dyc*dyc; if(hc<=0) continue;
    float h=sqrtf(hc); int xa=(int)(120-h)-1, xb=(int)(120+h)+1;   // only the visible circle
    int gy=y>>3, fy=y&7;
    for(int j=0;j<30;j++){
      int xs=j*8; if(xs+7<xa||xs>xb) continue;
      int c0[3],c1[3];
      for(int k=0;k<3;k++){
        c0[k]=g_grid[gy][j][k]*(8-fy)+g_grid[gy+1][j][k]*fy;
        c1[k]=g_grid[gy][j+1][k]*(8-fy)+g_grid[gy+1][j+1][k]*fy;
      }
      for(int i=0;i<8;i++){
        int x=xs+i, n=grain?g_grain[((y&15)<<4)|(x&15)]*grain/16:0;
        r[x]=Canvas::packDither(((c0[0]*(8-i)+c1[0]*i)>>6)+n,((c0[1]*(8-i)+c1[1]*i)>>6)+n,((c0[2]*(8-i)+c1[2]*i)>>6)+n,x,y);
      }
    }
  }
  spr.tGrid+=micros()-t0_;
}

static void degreeRing(int x,int y,float r,uint32_t col){
  spr.shadeRing(x,y,r,r-2.2f,[&](uint16_t* p,int,int,float,float,float d){
    float cov=clamp01(0.5f-(fabsf(d-(r-1.1f))-1.1f));
    Canvas::blend(p,col,(int)(cov*256));
  });
}
static void textAt(const String& s,int x,int y,const lgfx::IFont* f,uint32_t col,
                   textdatum_t dt=textdatum_t::middle_center){
  spr.setFont(f); spr.setTextDatum(dt); spr.setTextColor(col); spr.drawString(s,x,y);
}
static void trackedText(const char* s,int cx,int y,const lgfx::IFont* f,uint32_t col,int track){
  spr.setFont(f); char b[2]={0,0}; int w=0, n=strlen(s);
  for(int i=0;i<n;i++){ b[0]=s[i]; w+=spr.textWidth(b)+(i<n-1?track:0); }
  int x=cx-w/2; spr.setTextDatum(textdatum_t::middle_left); spr.setTextColor(col);
  for(int i=0;i<n;i++){ b[0]=s[i]; spr.drawString(b,x,y); x+=spr.textWidth(b)+track; }
}
static const lgfx::IFont* fitFont(const String& s,int maxW,const lgfx::IFont* const* fonts,int n){
  for(int i=0;i<n;i++){ spr.setFont(fonts[i]); if(spr.textWidth(s.c_str())<=maxW) return fonts[i]; }
  return fonts[n-1];
}
// Half-width of the visible round display at row y (minus a margin)
static int chordHalf(int y,int margin=0){
  float dy=y-119.5f, h=14400.0f-dy*dy; return h>0?(int)sqrtf(h)-margin:0;
}

// Pick the row font: the big one unless label + value wouldn't fit in 2*w
static const lgfx::IFont* rowFont(const String& l,const String& v,int w,const lgfx::IFont* big,const lgfx::IFont* small){
  spr.setFont(big); int need=spr.textWidth(l.c_str())+spr.textWidth(v.c_str())+10;
  return need<=2*w?big:small;
}
// Info rows: y positions that fit inside the circle
static int infoRowY(const InfoSpec& s,int i,int& top){
  bool hero=s.hero.length()>0;
  int n=s.n, gap=n>5?18:20;
  top=hero?118:max(78,124-(n*gap)/2);
  return top+i*gap;
}

// Anti-aliased round-capped arc (sweep from a0, degrees, clockwise)
struct ArcSDF {
  float rm,hw,a0,sweep,c0x,c0y,c1x,c1y;
  ArcSDF(float rm_,float hw_,float a0_,float sweep_):rm(rm_),hw(hw_),a0(a0_),sweep(sweep_){
    float r0=a0*DEG_TO_RAD, r1=(a0+sweep)*DEG_TO_RAD;
    c0x=cosf(r0)*rm; c0y=sinf(r0)*rm; c1x=cosf(r1)*rm; c1y=sinf(r1)*rm;
  }
  float sd(float dx,float dy,float d,float t) const {
    if(t<=sweep) return fabsf(d-rm)-hw;
    float e0=(dx-c0x)*(dx-c0x)+(dy-c0y)*(dy-c0y), e1=(dx-c1x)*(dx-c1x)+(dy-c1y)*(dy-c1y);
    return fsqrt(e0<e1?e0:e1)-hw;
  }
};
static void aaArc(float rm,float hw,float a0,float sweep,uint32_t col,int alpha=256){
  if(sweep<0.01f) return;
  ArcSDF a(rm,hw,a0,sweep);
  spr.shadeRing(120,120,rm+hw+1,rm-hw-1,[&](uint16_t* p,int,int,float dx,float dy,float d){
    float t=fastAtan2Deg(dy,dx)-a0; while(t<0) t+=360;
    float cov=clamp01(0.5f-a.sd(dx,dy,d,t));
    if(cov>0) Canvas::blend(p,col,(int)(cov*alpha));
  });
}
// Gauge value range as [t0,t1] fractions of the sweep
static void valueSpan(const GaugeSpec& g,float& t0,float& t1){
  float p=g.pct(); t0=0; t1=p;
  if(g.centerZero){ t0=p<0.5f?p:0.5f; t1=p<0.5f?0.5f:p; }
}

// Generic H-pattern used by styles without a bespoke one
static void genericShift(const CarData& d,uint32_t rail,uint32_t ring,uint32_t onFill,uint32_t onText,
                         uint32_t txt,const lgfx::IFont* font,float railW=2.5f){
  static float kx=120,ky=120;
  static const float gx[]={75,75,120,120,168}, gy[]={78,162,78,162,78};
  float tx=120,ty=120; if(d.gear>=1&&d.gear<=5){ tx=gx[d.gear-1]; ty=gy[d.gear-1]; }
  if(spr.firstBand()){ kx=lerpTo(kx,tx,0.35f); ky=lerpTo(ky,ty,0.35f); }
  spr.drawWideLine(75,120,168,120,railW,rail);
  spr.drawWideLine(75,78,75,162,railW,rail); spr.drawWideLine(120,78,120,162,railW,rail);
  spr.drawWideLine(168,78,168,120,railW,rail);
  for(int i=0;i<5;i++){
    bool on=(d.gear==i+1);
    spr.fillSmoothCircle(gx[i],gy[i],15,on?onFill:ring);
    spr.fillSmoothCircle(gx[i],gy[i],13,on?onFill:0);
    textAt(String(i+1),gx[i],gy[i]+1,font,on?onText:txt);
  }
  spr.fillSmoothCircle((int)kx,(int)ky,7,onFill);
  spr.fillSmoothCircle((int)kx,(int)ky,4,0);
}
