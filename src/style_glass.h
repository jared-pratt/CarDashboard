#pragma once
// ═════════════════════════════════════════════════════════════════════
//  LIQUID GLASS — frosted rings with rim light, liquid gradient arcs,
//  drifting colour blobs behind everything (they follow the reading).
// ═════════════════════════════════════════════════════════════════════
namespace glass {
  static uint32_t toneC(Tone t);
  // GRAPHITE GLASS = same renderer with colour drained out (see OPS_GRAPHITE below)
  static bool MONO=false;
  static uint32_t M(uint32_t c,float keep=0.10f){
    if(!MONO) return c;
    float l=0.30f*cR(c)+0.59f*cG(c)+0.11f*cB(c);
    return mixc(rgb(l*0.97f,l*0.99f,min(255.0f,l*1.06f)),c,keep);   // cool neutral grey
  }
  static const uint32_t WHITE=rgb(255,255,255), TXT2=rgb(200,206,224), TXT3=rgb(128,136,162);
  static const uint32_t BLUE=rgb(10,132,255),  TEAL=rgb(100,210,255), INDIGO=rgb(94,92,230);
  static const uint32_t PURPLE=rgb(191,90,242),PINK=rgb(255,55,95),   RED=rgb(255,69,58);
  static const uint32_t ORANGE=rgb(255,159,10),YELLOW=rgb(255,214,10),GREEN=rgb(48,209,88);
  static const uint32_t MINT=rgb(99,230,226);

  // Rim lighting: n = outward surface normal. Light from the top-left;
  // the opposite edge gets a weaker "refraction" highlight.
  static inline float rimShade(float nx,float ny){
    float s=-(nx*0.55f+ny*0.83f);
    return 0.18f+0.82f*(s>0?s*s:0.4f*s*s);
  }

  // Colour blobs drifting slowly behind frosted glass
  static void background(uint32_t m0,uint32_t m1,uint32_t m2){
    if(MONO){ m0=M(m0,0.05f); m1=M(m1,0.05f); m2=M(m2,0.10f); }
    if(spr.firstBand()){
      float t=(frameMs/250)*0.25f+curDisp*7.3f;   // 4 Hz drift: imperceptible, lets unchanged frames skip the SPI push
      float b0x=70+28*sinf(t*0.23f),     b0y=72+22*cosf(t*0.19f);
      float b1x=172+24*cosf(t*0.17f),    b1y=168+26*sinf(t*0.21f);
      float b2x=125+40*sinf(t*0.11f+1),  b2y=125+38*cosf(t*0.13f+2);
      bgGridCompute([&](int x,int y)->uint32_t{
        float v=y/240.0f;
        float r=MONO?20-12*v:14-9*v, g=MONO?21-12*v:16-10*v, b=MONO?25-14*v:36-24*v;
        auto add=[&](float bx,float by,float rad,uint32_t c,float k){
          float dx=x-bx,dy=y-by,f=1-(dx*dx+dy*dy)/(rad*rad); if(f<=0) return;
          f=f*f*k; r+=cR(c)*f; g+=cG(c)*f; b+=cB(c)*f;
        };
        add(b0x,b0y,135,m0,0.55f); add(b1x,b1y,130,m1,0.50f); add(b2x,b2y,95,m2,0.38f);
        return rgb(r>255?255:r, g>255?255:g, b>255?255:b);
      });
    }
    bgGridDraw();
    // Thin glass bezel around the edge of the round display
    spr.shadeRing(120,120,119.5f,115.5f,[&](uint16_t* p,int,int,float dx,float dy,float d){
      float e=clamp01(1.0f-fabsf(d-118.2f)/1.6f); if(e<=0) return;
      Canvas::blend(p,WHITE,(int)(e*rimShade(dx/d,dy/d)*120));
    });
  }

  // Frosted capsule / disc (horizontal or vertical) with rim light
  static void pill(int cx,int cy,int w,int h,uint32_t tint=WHITE,int alpha=34){
    float r=(w<h?w:h)*0.5f, hx=w*0.5f-r, hy=h*0.5f-r;
    spr.shadeRect(cx-w/2-1,cy-h/2-1,w+3,h+3,[&](uint16_t* p,int x,int y){
      float px=x-cx, py=y-cy, qx=fabsf(px)-hx, qy=fabsf(py)-hy;
      if(qx<0) qx=0; if(qy<0) qy=0;
      float d=fsqrt(qx*qx+qy*qy), sd=d-r;
      float cov=clamp01(0.5f-sd); if(cov<=0) return;
      Canvas::blend(p,tint,(int)(cov*alpha));
      float e=clamp01(1.0f-fabsf(sd+0.8f)/1.3f);
      if(e>0&&d>0.01f){
        float nx=(px<0?-qx:qx)/d, ny=(py<0?-qy:qy)/d;
        Canvas::blend(p,WHITE,(int)(e*cov*rimShade(nx,ny)*150));
      }
    });
  }
  // Soft coloured glow disc (for "lit" elements)
  static void glow(int cx,int cy,float r,uint32_t col,int alpha){
    spr.shadeRing(cx,cy,r,0,[&](uint16_t* p,int,int,float,float,float d){
      float k=1.0f-d/r; if(k<=0) return; Canvas::blend(p,col,(int)(k*k*alpha));
    });
  }

  struct ArcShape {
    float rm,hw,a0,sweep,c0x,c0y,c1x,c1y;
    ArcShape(float rm_,float hw_,float a0_,float sweep_):rm(rm_),hw(hw_),a0(a0_),sweep(sweep_){
      float r0=a0*DEG_TO_RAD, r1=(a0+sweep)*DEG_TO_RAD;
      c0x=cosf(r0)*rm; c0y=sinf(r0)*rm; c1x=cosf(r1)*rm; c1y=sinf(r1)*rm;
    }
    // signed distance to a round-capped arc; t = pixel angle relative to a0, [0,360)
    float sd(float dx,float dy,float d,float t) const {
      if(t<=sweep) return fabsf(d-rm)-hw;
      float e0=(dx-c0x)*(dx-c0x)+(dy-c0y)*(dy-c0y), e1=(dx-c1x)*(dx-c1x)+(dy-c1y)*(dy-c1y);
      return fsqrt(e0<e1?e0:e1)-hw;
    }
  };

  // Frosted track + liquid value arc with glow. Sweep 270° from 135°.
  static void arcGauge(const GaugeSpec& g,float rm=102,float hw=9,float glowR=6,bool showValue=true){
    float pct=g.pct();
    float t0=0,t1=pct; if(g.centerZero){ t0=pct<0.5f?pct:0.5f; t1=pct<0.5f?0.5f:pct; }
    ArcShape track(rm,hw,135,270), val(rm,hw,135+270*t0,270*(t1-t0));
    float outer=rm+hw+glowR+1, inner=rm-hw-glowR-1;
    spr.shadeRing(120,120,outer,inner,[&](uint16_t* p,int,int,float dx,float dy,float d){
      float a=fastAtan2Deg(dy,dx);
      float tt=a-135; if(tt<0) tt+=360;
      float sdT=track.sd(dx,dy,d,tt);
      float covT=clamp01(0.5f-sdT);
      if(covT>0){
        Canvas::blend(p,WHITE,(int)(covT*30));
        float e=clamp01(1.0f-fabsf(sdT+0.8f)/1.3f);
        if(e>0){
          float ux=dx/d, uy=dy/d, sgn=(d>rm)?1.0f:-1.0f;
          Canvas::blend(p,WHITE,(int)(e*covT*rimShade(ux*sgn,uy*sgn)*150));
        }
      }
      if(!showValue) return;
      float tv=a-val.a0; while(tv<0) tv+=360;
      float sdV=val.sd(dx,dy,d,tv);
      if(sdV>=glowR) return;
      float u=tt<=270?tt/270.0f:(tt>315?0.0f:1.0f);
      uint32_t col=g.solid?g.solid:grad3(g.stops,u);
      if(MONO) col=g.heroTone==T_BAD?RED:mixc(rgb(232,236,244),col,0.16f);   // silver, red only when it matters
      if(sdV>0){ float k=1.0f-sdV/glowR; Canvas::blend(p,col,(int)(k*k*(MONO?60:95))); }
      float covV=clamp01(0.5f-sdV);
      if(covV>0){
        float h=(d-rm)/hw;                                  // -1 inner … +1 outer
        uint32_t c2=h>0?mixc(col,WHITE,h*h*0.5f):col;       // glossy outer edge
        Canvas::blend(p,c2,(int)(covV*245));
      }
    });
  }

  static void dialLabels(const GaugeSpec& g,float r){
    spr.setFont(&fonts::DejaVu9); spr.setTextDatum(textdatum_t::middle_center); spr.setTextColor(TXT3);
    for(int i=0;i<=g.ticks;i++){
      float t=(float)i/g.ticks, v=(g.mn+(g.mx-g.mn)*t)/g.tickDiv, rad=(135+270*t)*DEG_TO_RAD;
      char b[8]; snprintf(b,sizeof(b),"%d",(int)roundf(v));
      spr.drawString(g.labels?g.labels[i]:b,120+(int)(cosf(rad)*r),120+(int)(sinf(rad)*r));
    }
  }

  static void pageDots(){
    int cur=curPage, total=curPages; if(total<2) return;
    int w=(total-1)*9+12, x=120-w/2;
    for(int i=0;i<total;i++){
      if(i==cur){ spr.fillSmoothRoundRect(x,222,12,5,2,WHITE); x+=12+4; }
      else      { spr.fillSmoothCircle(x+2,224,2,TXT3); x+=5+4; }
    }
  }

  static void hero(const String& s,int y,bool degree,uint32_t col=WHITE,int maxW=150,bool huge=false){
    static const lgfx::IFont* const F[]={&fonts::DejaVu72,&fonts::DejaVu56,&fonts::DejaVu40,&fonts::DejaVu24};
    const lgfx::IFont* f=huge?fitFont(s,maxW,F,4):fitFont(s,maxW,F+1,3);
    spr.setFont(f); int w=spr.textWidth(s.c_str());
    int x=degree?114:120;
    textAt(s,x,y,f,col);
    if(degree){ int fh=(f==&fonts::DejaVu56)?40:(f==&fonts::DejaVu40)?29:17; degreeRing(x+w/2+7,y-fh/2+3,fh>30?5.5f:4.0f,col); }
  }

  static void gaugeScreen(const GaugeSpec& g){
    uint32_t reactive=g.solid?g.solid:grad3(g.stops,g.pct());
    background(g.mood[0],g.mood[1],reactive);
    arcGauge(g);
    dialLabels(g,79);
    trackedText(g.title,120,66,&fonts::DejaVu9,TXT2,2);
    hero(g.valid?g.hero:String("--"),116,g.valid&&g.heroDegree,g.valid?toneC(g.heroTone):TXT3);
    if(g.unit&&g.unit[0]) textAt(g.unit,120,150,&fonts::DejaVu12,TXT2);
    if(g.sub.length()){
      spr.setFont(&fonts::DejaVu12); int w=spr.textWidth(g.sub.c_str())+26;
      int sy=w>96?191:178;                    // wide: drop below the min/max dial numbers
      pill(120,sy,w,22,g.subTone==T_NORM?WHITE:toneC(g.subTone),g.subTone==T_NORM?34:70);
      textAt(g.sub,120,sy,&fonts::DejaVu12,WHITE);
    }
    if(g.hint) textAt(g.hint,120,208,&fonts::DejaVu9,TXT3);
    pageDots();
  }

  // ── Centre: speed + Corolla with floor reflection ──────────────────
  static void speedScene(const CarData& d){
    float mph=uSpeed(d.speed_kph);   // in the display unit
    GaugeSpec g; g.val=mph; g.mn=0; g.mx=SPEED_FULL;
    g.stops[0]=TEAL; g.stops[1]=BLUE; g.stops[2]=PURPLE;
    background(BLUE,TEAL,grad3(g.stops,clamp01(mph/SPEED_FULL)));
    arcGauge(g,111,4,5);
    hero(String((int)roundf(mph)),70,false,WHITE,180,true);
    trackedText(U_SPEED_CAP,120,106,&fonts::DejaVu9,TXT2,3);
    const int carX=(240-COROLLA_W)/2, carY=120, floorY=carY+COROLLA_H;
    // floor line, fading at the ends
    for(int x=24;x<216;x++){
      float f=1.0f-fabsf((float)(x-120))/96.0f; spr.blendPixel(x,floorY,WHITE,(int)(f*f*120));
    }
    // lane dashes sliding with speed
    float off=fmodf(laneShift*2.0f,40.0f); if(off<0) off+=40;
    for(float x=off-40;x<240;x+=40){
      for(int i=0;i<16;i++){
        int px=(int)x+i; if(px<30||px>210) continue;
        float f=1.0f-fabsf((float)(px-120))/90.0f; spr.blendPixel(px,floorY+5,WHITE,(int)(f*70));
      }
    }
    draw1BPPBitmap(carX,carY,corolla_bits,COROLLA_W,COROLLA_H,rgb(238,242,255),true);
    // reflection
    const int bpr=(COROLLA_W+7)/8, refl=26;
    for(int yy=0;yy<refl;yy++){
      int sy=COROLLA_H-1-yy, ty=floorY+2+yy; if(!spr.row(ty)) continue;
      int a=(int)(64*(1.0f-yy/(float)refl));
      for(int xb=0;xb<bpr;xb++){
        uint8_t b=pgm_read_byte(&corolla_bits[sy*bpr+xb]); if(!b) continue;
        for(int bit=0;bit<8;bit++){ int xx=xb*8+bit; if(xx<COROLLA_W&&(b&(1<<bit))) spr.blendPixel(carX+(COROLLA_W-1-xx),ty,WHITE,a); }
      }
    }
    pageDots();
  }

  static void shiftPattern(const CarData& d){
    static float kx=120,ky=120;
    static const float gx[]={75,75,120,120,168}, gy[]={78,162,78,162,78};
    float tx=120,ty=120; if(d.gear>=1&&d.gear<=5){ tx=gx[d.gear-1]; ty=gy[d.gear-1]; }
    if(spr.firstBand()){ kx=lerpTo(kx,tx,0.35f); ky=lerpTo(ky,ty,0.35f); }
    background(INDIGO,BLUE,d.gear>0?TEAL:PURPLE);
    pill(120,120,128,8); pill(75,120,8,92); pill(120,120,8,92); pill(168,99,8,50);
    for(int i=0;i<5;i++){
      bool on=(d.gear==i+1);
      if(on){ glow(gx[i],gy[i],30,M(BLUE,0.25f),150); spr.fillSmoothCircle(gx[i],gy[i],16,M(BLUE,0.25f)); }
      pill(gx[i],gy[i],32,32,WHITE,on?40:28);
      textAt(String(i+1),gx[i],gy[i]+1,&fonts::DejaVu18,on?WHITE:TXT2);
    }
    glow((int)kx,(int)ky,16,WHITE,90);
    spr.fillSmoothCircle((int)kx,(int)ky,6,WHITE);
    textAt(ordinal(d.gear),120,197,&fonts::DejaVu18,WHITE);
    char sb[28]; snprintf(sb,sizeof(sb),"%d %s   %d rpm",(int)uSpeed(d.speed_kph),U_SPEED,(int)d.rpm);
    textAt(sb,120,213,&fonts::DejaVu9,TXT2);
    pageDots();
  }

  static void odometer(const CarData& d){
    background(rgb(40,200,140),BLUE,MINT);
    GaugeSpec g; arcGauge(g,102,9,6,false);
    trackedText("ODOMETER",120,64,&fonts::DejaVu9,TXT2,2);
    hero(fmtThousands((long)uDist(d.odo_mi)),100,false,WHITE,176);
    textAt(U_DIST_WORD,120,130,&fonts::DejaVu12,TXT2);
    char tb[24]; snprintf(tb,sizeof(tb),d.trip_mi<100?"Trip  %.2f mi":"Trip  %.1f mi",d.trip_mi);
    spr.setFont(&fonts::DejaVu12); int w=spr.textWidth(tb)+28;
    pill(120,166,w,24); textAt(tb,120,166,&fonts::DejaVu12,WHITE);
    textAt("trip resets each drive",120,194,&fonts::DejaVu9,TXT3);
    pageDots();
  }

  static uint32_t toneC(Tone t){
    if(MONO) switch(t){ case T_DIM: return TXT3; case T_GOOD: return rgb(170,222,184); case T_WARN: return rgb(255,186,100);
                        case T_BAD: return RED; default: return WHITE; }
    switch(t){ case T_DIM: return TXT3; case T_GOOD: return GREEN; case T_WARN: return ORANGE;
               case T_BAD: return RED; case T_ACCENT: return TEAL; default: return WHITE; }
  }

  // Apple-style list: title, optional hero value, label/value rows with hairlines
  static void infoScreen(const InfoSpec& s){
    background(s.mood[0]?s.mood[0]:BLUE,s.mood[1]?s.mood[1]:INDIGO,s.heroTone==T_NORM?TEAL:toneC(s.heroTone));
    bool hasHero=s.hero.length()>0;
    trackedText(s.title,120,hasHero?46:56,&fonts::DejaVu9,TXT2,2);
    if(hasHero){
      static const lgfx::IFont* const F[]={&fonts::DejaVu40,&fonts::DejaVu24,&fonts::DejaVu18};
      const lgfx::IFont* f=fitFont(s.hero,170,F,3);
      textAt(s.hero,120,80,f,toneC(s.heroTone));
      if(s.unit&&s.unit[0]) textAt(s.unit,120,104,&fonts::DejaVu9,TXT2);
    }
    int top; for(int i=0;i<s.n;i++){
      int y=infoRowY(s,i,top), w=min(82,chordHalf(y,18));
      const lgfx::IFont* f=rowFont(s.rows[i].label,s.rows[i].value,w,&fonts::DejaVu12,&fonts::DejaVu9);
      textAt(s.rows[i].label,120-w,y,f,TXT2,textdatum_t::middle_left);
      textAt(s.rows[i].value,120+w,y,f,toneC(s.rows[i].tone),textdatum_t::middle_right);
      if(i<s.n-1) for(int x=120-w;x<=120+w;x++) spr.blendPixel(x,y+10,WHITE,34);
    }
    int last=s.n?infoRowY(s,s.n-1,top):120;
    if(s.hint&&last<196) textAt(s.hint,120,207,&fonts::DejaVu9,TXT3);
    pageDots();
  }

  static void toast(const char* title,const String& detail,float level){
    pill(120,120,184,60,rgb(18,20,38),236);
    trackedText(title,120,108,&fonts::DejaVu12,WHITE,2);
    if(level>=0){
      pill(120,132,124,8,WHITE,40);
      int w=(int)(120*clamp01(level)); if(w>=6) spr.fillSmoothRoundRect(60,129,w,6,3,M(TEAL,0.2f));
    } else if(detail.length()) textAt(detail,120,131,&fonts::DejaVu12,TXT2);
  }
  static void alert(const char* l1,const String& l2){
    glow(120,120,96,RED,150);
    pill(120,120,196,72,rgb(90,8,10),230);
    textAt(l1,120,108,&fonts::DejaVu18,WHITE);
    textAt(l2,120,133,&fonts::DejaVu12,rgb(255,210,205));
  }
  static void chip(const char* text){
    spr.setFont(&fonts::DejaVu9); int w=spr.textWidth(text)+22;
    pill(120,40,w,16,rgb(10,12,24),190); textAt(text,120,40,&fonts::DejaVu9,WHITE);
  }
  static const StyleOps OPS={"LIQUID GLASS",gaugeScreen,infoScreen,speedScene,shiftPattern,odometer,toast,alert,chip,rgb(10,132,255)};

  // GRAPHITE GLASS: the same glass in neutral graphite + silver
  struct Mono { Mono(){ MONO=true; } ~Mono(){ MONO=false; } };
  static void gGauge(const GaugeSpec& g){ Mono m; gaugeScreen(g); }
  static void gInfo(const InfoSpec& s){ Mono m; infoScreen(s); }
  static void gSpeed(const CarData& d){ Mono m; speedScene(d); }
  static void gShift(const CarData& d){ Mono m; shiftPattern(d); }
  static void gOdo(const CarData& d){ Mono m; odometer(d); }
  static void gToast(const char* t,const String& d,float l){ Mono m; toast(t,d,l); }
  static void gAlert(const char* a,const String& b){ Mono m; alert(a,b); }
  static void gChip(const char* t){ Mono m; chip(t); }
  static const StyleOps OPS_GRAPHITE={"GRAPHITE GLASS",gGauge,gInfo,gSpeed,gShift,gOdo,gToast,gAlert,gChip,rgb(220,224,232)};
}
