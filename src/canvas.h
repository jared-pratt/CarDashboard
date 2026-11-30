#pragma once
// ─────────────────────────────────────────────────────────────────────
//  Canvas — full-colour (RGB565) rendering for 240x240 displays using a
//  240x120 band sprite. Each frame is drawn twice (top band, bottom band)
//  and pushed in two halves. That gives 16-bit colour while using the same
//  57.6 KB of RAM the old 8-bit full-frame sprite used, which leaves room
//  for the BLE stack.
//
//  All drawing calls take full-screen coordinates; the band offset is
//  applied here, so render code never has to know about bands.
//
//  Colours: pass rgb(r,g,b) (RGB888 in a uint32_t). LovyanGFX treats
//  uint32_t as RGB888 and int/uint16_t as RGB565 (e.g. TFT_WHITE).
// ─────────────────────────────────────────────────────────────────────
#include <LovyanGFX.hpp>
#ifndef RENDER_BAND_ROWS
#define RENDER_BAND_ROWS 80
#endif
#if defined(ESP_PLATFORM)
  #include <esp_heap_caps.h>
  #define CANVAS_ALLOC(n) heap_caps_malloc((n),MALLOC_CAP_DMA|MALLOC_CAP_8BIT)
#else
  #include <cstdlib>
  #define CANVAS_ALLOC(n) malloc(n)
#endif

static inline uint32_t rgb(uint8_t r, uint8_t g, uint8_t b){
  return (uint32_t)r<<16 | (uint32_t)g<<8 | b;
}
static inline uint8_t cR(uint32_t c){ return c>>16; }
static inline uint8_t cG(uint32_t c){ return c>>8;  }
static inline uint8_t cB(uint32_t c){ return c;     }
static inline uint32_t mixc(uint32_t a, uint32_t b, float t){
  if(t<=0) return a; if(t>=1) return b;
  return rgb(cR(a)+(cR(b)-cR(a))*t, cG(a)+(cG(b)-cG(a))*t, cB(a)+(cB(b)-cB(a))*t);
}
static inline uint32_t scalec(uint32_t c, float k){
  auto s=[&](int v){ int o=(int)(v*k); return (uint8_t)(o<0?0:o>255?255:o); };
  return rgb(s(cR(c)), s(cG(c)), s(cB(c)));
}
// 3-stop gradient, t in 0..1
static inline uint32_t grad3(const uint32_t s[3], float t){
  return t<0.5f ? mixc(s[0],s[1],t*2.0f) : mixc(s[1],s[2],(t-0.5f)*2.0f);
}

// Fast math for per-pixel shaders. Measured on this ESP32 build: a float divide ~55 cycles, sqrtf ~80,
// floorf ~65 (library calls). These use only multiplies and are accurate to ~1e-6 relative.
static inline int ffloor(float x){ int i=(int)x; return i-(x<(float)i); }
static inline float frsqrt(float x){            // 1/sqrt(x), x>0
  union{ float f; uint32_t i; } u; u.f=x; u.i=0x5f375a86u-(u.i>>1);
  float y=u.f; y=y*(1.5f-0.5f*x*y*y); y=y*(1.5f-0.5f*x*y*y); return y;
}
static inline float fsqrt(float x){ return x>1e-12f?x*frsqrt(x):0.0f; }
static inline float frecip(float x){ float r=frsqrt(x); return r*r; }   // 1/x, x>0

// atan2 in degrees, [-180,180], ~0.01° error — much cheaper than atan2f
static inline float fastAtan2Deg(float y, float x){
  float ax=fabsf(x), ay=fabsf(y);
  float mx=ax>ay?ax:ay, mn=ax>ay?ay:ax;
  if(mx<1e-6f) return 0.0f;
  float a=mn*frecip(mx), s=a*a;
  float r=((-0.0464964749f*s+0.15931422f)*s-0.327622764f)*s*a+a;
  if(ay>ax) r=1.57079637f-r;
  if(x<0)   r=3.14159274f-r;
  if(y<0)   r=-r;
  return r*57.2957795f;
}
static inline float clamp01(float v){ return v<0?0:v>1?1:v; }
// Cheap deterministic hash noise
static inline uint32_t hash2(int x,int y,uint32_t seed=0){
  uint32_t h=(uint32_t)x*374761393u+(uint32_t)y*668265263u+seed*2246822519u;
  h=(h^(h>>13))*1274126177u; return h^(h>>16);
}
static inline float hashf(int x,int y,uint32_t seed=0){ return (hash2(x,y,seed)&1023)*(1.0f/1023.0f); }
// Smooth 1-D value noise in [-1,1]
static inline float noise1(float x,uint32_t seed){
  int i=ffloor(x); float f=x-i; f=f*f*(3-2*f);
  float a=hashf(i,0,seed)*2-1, b=hashf(i+1,0,seed)*2-1;
  return a+(b-a)*f;
}

class Canvas {
public:
  static constexpr int W=240, H=240, BAND=RENDER_BAND_ROWS, NB=H/BAND;
  static_assert(H%BAND==0,"RENDER_BAND_ROWS must divide 240");
  LGFX_Sprite spr;
  int oy=0;          // y of the band currently being drawn

  explicit Canvas(lgfx::LovyanGFX* parent) : spr(parent) {}

  // Two band buffers: while one is being sent to the panel by DMA, the next
  // band is drawn into the other, so drawing and SPI transfer overlap.
  uint16_t* buf[2]={nullptr,nullptr}; int cur=0; bool dual=false;
  bool begin(){
    setDim(256);
    buf[0]=(uint16_t*)CANVAS_ALLOC(W*BAND*2);
    if(!buf[0]) return false;
    // second buffer only if enough RAM is left for the tasks + BLE connections
#if defined(ESP_PLATFORM)
    if(heap_caps_get_free_size(MALLOC_CAP_8BIT)>(size_t)(W*BAND*2+90000)) buf[1]=(uint16_t*)CANVAS_ALLOC(W*BAND*2);
#else
    buf[1]=(uint16_t*)CANVAS_ALLOC(W*BAND*2);
#endif
    dual=buf[1]!=nullptr;
    use(0);
    return true;
  }
  void use(int k){ cur=k; spr.setBuffer(buf[k],W,BAND,16); }
  bool firstBand() const { return oy==0; }

  // Software brightness: 256 = full. Applied to each band just before push.
  int dim=256; uint8_t lut5[32], lut6[64];
  void setDim(int d){
    dim=d<8?8:d>256?256:d;
    for(int i=0;i<32;i++) lut5[i]=(uint8_t)((i*dim+128)>>8);
    for(int i=0;i<64;i++) lut6[i]=(uint8_t)((i*dim+128)>>8);
  }
  void applyDim(){
    if(dim>=256) return;
    uint16_t* p=buf[cur];
    for(int i=0;i<W*BAND;i++){
      uint16_t v=p[i]; if(!v) continue;
      uint16_t s=(uint16_t)((v>>8)|(v<<8));
      s=(uint16_t)((lut5[s>>11]<<11)|(lut6[(s>>5)&63]<<5)|lut5[s&31]);
      p[i]=(uint16_t)((s>>8)|(s<<8));
    }
  }

  // Render one full display: calls draw() once per band. A band is only
  // sent over SPI when its pixels changed since the last push to that
  // display (fingerprint compare) — static screens cost almost nothing.
  // Pushes are DMA and asynchronous; the panel transaction stays open until
  // the next display needs the bus (or flush()).
  uint32_t lastHash[4][NB]={{0}};
  uint32_t pushes=0, skips=0, drawUs=0, waitUs=0;
  lgfx::LovyanGFX* open=nullptr;
  template<class F> void frame(lgfx::LovyanGFX* dst, int id, F&& draw){
    for(int b=0; b<H; b+=BAND){
      oy=b;
      if(!dual&&open) open->waitDMA();          // single buffer: can't draw until it's sent
      uint32_t t0=micros();
      spr.setFont(&fonts::Font0); spr.setTextSize(1);
      spr.setTextDatum(textdatum_t::top_left);
      draw();
      applyDim();
      uint32_t h=bandHash(); int bi=b/BAND;
      uint32_t t1=micros(); drawUs+=t1-t0;
      if(id<0||id>3||h!=lastHash[id][bi]){
        if(open!=dst){ if(open) open->endWrite(); dst->startWrite(); open=dst; }
        dst->pushImageDMA(0,b,W,BAND,(const lgfx::swap565_t*)buf[cur]);
        pushes++;
        if(id>=0&&id<=3) lastHash[id][bi]=h;
        if(dual) use(cur^1);                    // draw the next band into the other buffer
      } else skips++;
      waitUs+=micros()-t1;
    }
    oy=0;
  }
  // Finish any transfer in flight and release the bus
  void flush(){ if(open){ uint32_t t=micros(); open->endWrite(); waitUs+=micros()-t; open=nullptr; } }
  template<class F> void frame(lgfx::LovyanGFX* dst, F&& draw){ frame(dst,-1,draw); }
  void invalidate(){ memset(lastHash,0,sizeof(lastHash)); }
  uint32_t bandHash() const {
    const uint32_t* p=(const uint32_t*)buf[cur]; uint32_t h=2166136261u;
    for(int i=0;i<W*BAND/2;i+=2){ h=(h^p[i])*16777619u; h=(h^p[i+1])*16777619u; }
    return h|1;   // never 0, so a cleared table always pushes
  }

  // ── Forwarders (screen coords → band coords) ───────────────────────
  template<class T> void fillScreen(T c){ spr.fillScreen(c); }
  template<class T> void drawPixel(int x,int y,T c){ spr.drawPixel(x,y-oy,c); }
  template<class T> void drawLine(int x0,int y0,int x1,int y1,T c){ spr.drawLine(x0,y0-oy,x1,y1-oy,c); }
  template<class T> void drawFastHLine(int x,int y,int w,T c){ spr.drawFastHLine(x,y-oy,w,c); }
  template<class T> void drawFastVLine(int x,int y,int h,T c){ spr.drawFastVLine(x,y-oy,h,c); }
  template<class T> void fillRect(int x,int y,int w,int h,T c){ spr.fillRect(x,y-oy,w,h,c); }
  template<class T> void drawRect(int x,int y,int w,int h,T c){ spr.drawRect(x,y-oy,w,h,c); }
  template<class T> void fillRoundRect(int x,int y,int w,int h,int r,T c){ spr.fillRoundRect(x,y-oy,w,h,r,c); }
  template<class T> void drawRoundRect(int x,int y,int w,int h,int r,T c){ spr.drawRoundRect(x,y-oy,w,h,r,c); }
  template<class T> void fillSmoothRoundRect(int x,int y,int w,int h,int r,T c){ spr.fillSmoothRoundRect(x,y-oy,w,h,r,c); }
  template<class T> void drawCircle(int x,int y,int r,T c){ spr.drawCircle(x,y-oy,r,c); }
  template<class T> void fillCircle(int x,int y,int r,T c){ spr.fillCircle(x,y-oy,r,c); }
  template<class T> void fillSmoothCircle(int x,int y,int r,T c){ spr.fillSmoothCircle(x,y-oy,r,c); }
  template<class T> void fillArc(int x,int y,int r0,int r1,float a0,float a1,T c){ spr.fillArc(x,y-oy,r0,r1,a0,a1,c); }
  template<class T> void drawArc(int x,int y,int r0,int r1,float a0,float a1,T c){ spr.drawArc(x,y-oy,r0,r1,a0,a1,c); }
  template<class T> void fillTriangle(int x0,int y0,int x1,int y1,int x2,int y2,T c){ spr.fillTriangle(x0,y0-oy,x1,y1-oy,x2,y2-oy,c); }
  // profiling: time spent in the expensive primitives (µs, reset by the perf log)
  uint32_t tWedge=0, tShade=0, tGrid=0, tText=0, nWedge=0;
  // skip lines that can't touch the current band (each band redraws the whole scene)
  bool missesBand(int y0,int y1,float r) const { float rr=r+2.0f; return (y0>y1?y0:y1)+rr<oy||(y0<y1?y0:y1)-rr>oy+BAND; }
  template<class T> void drawWideLine(int x0,int y0,int x1,int y1,float r,T c){ if(missesBand(y0,y1,r)) return; uint32_t t=micros(); spr.drawWideLine(x0,y0-oy,x1,y1-oy,r,c); tWedge+=micros()-t; nWedge++; }
  template<class T> void drawWedgeLine(int x0,int y0,int x1,int y1,float r0,float r1,T c){ if(missesBand(y0,y1,r0>r1?r0:r1)) return; uint32_t t=micros(); spr.drawWedgeLine(x0,y0-oy,x1,y1-oy,r0,r1,c); tWedge+=micros()-t; nWedge++; }
  // RGB888 colours (what every style uses) take the fast path below
  void drawWideLine(int x0,int y0,int x1,int y1,float r,uint32_t c){ if(missesBand(y0,y1,r)) return; uint32_t t=micros(); wedgeFast(x0,y0,x1,y1,r,r,c); tWedge+=micros()-t; nWedge++; }
  void drawWedgeLine(int x0,int y0,int x1,int y1,float r0,float r1,uint32_t c){ if(missesBand(y0,y1,r0>r1?r0:r1)) return; uint32_t t=micros(); wedgeFast(x0,y0,x1,y1,r0,r1,c); tWedge+=micros()-t; nWedge++; }
  // Anti-aliased wedge (a capsule whose radius goes r0 → r1), blended straight into the band. Only visits
  // the pixels near the line on each row, so short ink strokes cost a fraction of the generic routine.
  void wedgeFast(float x0,float y0,float x1,float y1,float r0,float r1,uint32_t c){
    float R=(r0>r1?r0:r1)+0.6f;
    int ya=(int)floorf((y0<y1?y0:y1)-R), yb=(int)ceilf((y0>y1?y0:y1)+R);
    if(ya<oy) ya=oy; if(yb>oy+BAND-1) yb=oy+BAND-1; if(ya>yb) return;
    float dx=x1-x0, dy=y1-y0, L2=dx*dx+dy*dy, inv=L2>1e-6f?1.0f/L2:0.0f, dr=r1-r0;
    float idy=fabsf(dy)>1e-3f?1.0f/dy:0.0f;
    for(int y=ya;y<=yb;y++){
      float ta=0, tb=1;
      if(idy!=0){ ta=(y-R-y0)*idy; tb=(y+R-y0)*idy; if(ta>tb){ float s=ta; ta=tb; tb=s; }
                  ta=ta<0?0:ta>1?1:ta; tb=tb<0?0:tb>1?1:tb; }
      float xa_=x0+ta*dx, xb_=x0+tb*dx; if(xa_>xb_){ float s=xa_; xa_=xb_; xb_=s; }
      int xa=(int)floorf(xa_-R), xb=(int)ceilf(xb_+R); if(xa<0) xa=0; if(xb>W-1) xb=W-1;
      uint16_t* rw=buf[cur]+(y-oy)*W; float py=y-y0;
      for(int x=xa;x<=xb;x++){
        float px=x-x0, t=(px*dx+py*dy)*inv; t=t<0?0:t>1?1:t;
        float r=r0+dr*t, ex=px-t*dx, ey=py-t*dy, d2=ex*ex+ey*ey, ro=r+0.5f;
        if(d2>=ro*ro) continue;
        float ri=r-0.5f;
        blend(rw+x,c,(ri>0&&d2<=ri*ri)?256:(int)((ro-fsqrt(d2))*256));
      }
    }
  }
  template<class T> void fillRectAlpha(int x,int y,int w,int h,uint8_t a,T c){ spr.fillRectAlpha(x,y-oy,w,h,a,c); }
  template<class T> void setTextColor(T c){ spr.setTextColor(c); }
  void setTextSize(float s){ spr.setTextSize(s); }
  void setTextDatum(textdatum_t d){ spr.setTextDatum(d); }
  void setFont(const lgfx::IFont* f){ spr.setFont(f); }
  template<class S> void drawString(const S& s,int x,int y){ uint32_t t=micros(); spr.drawString(s,x,y-oy); tText+=micros()-t; }
  int textWidth(const char* s){ return spr.textWidth(s); }

  // ── Direct pixel access (sprite stores byte-swapped RGB565) ────────
  uint16_t* row(int y){
    int ly=y-oy; if(ly<0||ly>=BAND) return nullptr;
    return buf[cur] + ly*W;
  }
  static inline void unpack(uint16_t v,int& r,int& g,int& b){
    uint16_t s=(uint16_t)((v>>8)|(v<<8));
    r=(s>>11)&31; g=(s>>5)&63; b=s&31;
    r=(r<<3)|(r>>2); g=(g<<2)|(g>>4); b=(b<<3)|(b>>2);
  }
  static inline uint16_t pack(int r,int g,int b){
    if(r<0)r=0; if(r>255)r=255; if(g<0)g=0; if(g>255)g=255; if(b<0)b=0; if(b>255)b=255;
    uint16_t s=(uint16_t)(((r&0xF8)<<8)|((g&0xFC)<<3)|(b>>3));
    return (uint16_t)((s>>8)|(s<<8));
  }
  // Ordered dither — hides RGB565 banding in smooth gradients
  static inline uint16_t packDither(int r,int g,int b,int x,int y){
    static const uint8_t bayer[16]={0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5};
    int d=bayer[((y&3)<<2)|(x&3)];
    return pack(r+(d>>1), g+(d>>2), b+(d>>1));
  }
  // pack without clamping (only for values known to be 0..255)
  static inline uint16_t packNC(int r,int g,int b){
    uint16_t s=(uint16_t)(((r&0xF8)<<8)|((g&0xFC)<<3)|(b>>3));
    return (uint16_t)((s>>8)|(s<<8));
  }
  // a: 0..256. The result always lies between the two colours, so no clamping is needed.
  static inline void blend(uint16_t* p, uint32_t c, int a){
    if(a<=0) return;
    if(a>=256){ *p=packNC(cR(c),cG(c),cB(c)); return; }
    int r,g,b; unpack(*p,r,g,b);
    r+=((cR(c)-r)*a)>>8; g+=((cG(c)-g)*a)>>8; b+=((cB(c)-b)*a)>>8;
    *p=packNC(r,g,b);
  }
  // Multiply blend (watercolour / ink on paper): out = dst * mix(1, c, a)
  static inline void multiply(uint16_t* p, uint32_t c, int a){
    if(a<=0) return; if(a>256) a=256;
    int r,g,b; unpack(*p,r,g,b);
    int mr=256-((255-cR(c))*a>>8), mg=256-((255-cG(c))*a>>8), mb=256-((255-cB(c))*a>>8);
    *p=packNC(r*mr>>8, g*mg>>8, b*mb>>8);
  }
  void blendPixel(int x,int y,uint32_t c,int a){
    if(x<0||x>=W) return; uint16_t* r=row(y); if(r) blend(r+x,c,a);
  }

  // Calls fn(px, x, y, dx, dy, d) for every pixel whose distance d from
  // (cx,cy) lies in [ri-1, ro+1] and which falls in the current band.
  template<class F> void shadeRing(float cx,float cy,float ro,float ri,F&& fn){
    struct T_{ uint32_t& a; uint32_t t; ~T_(){ a+=micros()-t; } } tm_{tShade,micros()};
    int y0=(int)floorf(cy-ro-1), y1=(int)ceilf(cy+ro+1);
    if(y0<oy) y0=oy; if(y1>oy+BAND-1) y1=oy+BAND-1;
    float ro2=(ro+1)*(ro+1); float rim=ri-1>0?ri-1:0; float ri2=rim*rim;
    for(int y=y0;y<=y1;y++){
      float dy=y-cy, dy2=dy*dy; if(dy2>ro2) continue;
      uint16_t* r=row(y);
      float xo=sqrtf(ro2-dy2);
      int xa=(int)floorf(cx-xo), xb=(int)ceilf(cx+xo);
      if(xa<0)xa=0; if(xb>W-1)xb=W-1;
      float xi=dy2<ri2?sqrtf(ri2-dy2):-1.0f;
      for(int x=xa;x<=xb;x++){
        float dx=x-cx;
        if(xi>0&&dx>-xi&&dx<xi){ x=(int)floorf(cx+xi); continue; }
        fn(r+x,x,y,dx,dy,fsqrt(dx*dx+dy2));
      }
    }
  }
  // Calls fn(px, x, y) for every pixel of the rect inside the current band.
  template<class F> void shadeRect(int x0,int y0,int w,int h,F&& fn){
    struct T_{ uint32_t& a; uint32_t t; ~T_(){ a+=micros()-t; } } tm_{tShade,micros()};
    int y1=y0+h-1, x1=x0+w-1;
    if(y0<oy) y0=oy; if(y1>oy+BAND-1) y1=oy+BAND-1;
    if(x0<0)x0=0; if(x1>W-1)x1=W-1;
    for(int y=y0;y<=y1;y++){ uint16_t* r=row(y); for(int x=x0;x<=x1;x++) fn(r+x,x,y); }
  }
};
