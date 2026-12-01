#pragma once
// ═════════════════════════════════════════════════════════════════════
//  SKETCH — ink and watercolour on warm paper. Strokes wobble and
//  "boil" a few times a second like hand-drawn animation; values are
//  painted as watercolour washes with pigment pooling at the edges;
//  numbers are drawn with a hand-made stroke font.
// ═════════════════════════════════════════════════════════════════════
namespace sketch {
  static const uint32_t PAPER=rgb(244,237,222), INK=rgb(38,42,62), PENCIL=rgb(120,116,108), FAINT=rgb(178,170,156);
  static const uint32_t ULTRA=rgb(70,100,205), SAP=rgb(96,160,74), SIENNA=rgb(196,98,52), CRIMSON=rgb(205,46,62);
  static const uint32_t OCHRE=rgb(222,168,58), CERULEAN=rgb(64,150,206), VIOLET=rgb(128,84,168), PAYNE=rgb(84,94,114);

  static uint32_t seed(uint32_t k=0){ return (frameMs/300)*7919u+curDisp*104729u+k*31u; }
  // turn a vivid UI colour into something that reads like pigment on paper
  static uint32_t pigment(uint32_t c){ return mixc(c,rgb(118,104,92),0.28f); }
  static uint32_t toneC(Tone t){
    switch(t){ case T_DIM: return PENCIL; case T_GOOD: return rgb(52,120,52); case T_WARN: return rgb(186,112,20);
               case T_BAD: return CRIMSON; case T_ACCENT: return ULTRA; default: return INK; }
  }

  // ── Paper ──────────────────────────────────────────────────────────
  static void paper(bool ruled=false){
    if(spr.firstBand()){
      uint32_t s0=curDisp*17u;
      bgGridCompute([&](int x,int y)->uint32_t{
        float dx=x-120,dy=y-112, d=sqrtf(dx*dx+dy*dy)/124.0f, k=1-0.09f*d*d*d*d;
        float blot=(hashf(x/24,y/24,s0)-0.5f)*7;          // faint aged-paper blotches
        return rgb(constrain(cR(PAPER)*k+blot,0.0f,255.0f),constrain(cG(PAPER)*k+blot,0.0f,255.0f),
                   constrain(cB(PAPER)*k+blot*1.4f,0.0f,255.0f));
      });
    }
    bgGridDraw(5);
    if(ruled){   // notebook: blue rules + red margin
      for(int y=46;y<232;y+=20){
        int h=chordHalf(y,6); uint16_t* r=spr.row(y); if(!r||h<=0) continue;
        for(int x=120-h;x<=120+h;x++) Canvas::multiply(r+x,rgb(150,180,220),110);
      }
      for(int y=spr.oy;y<spr.oy+Canvas::BAND;y++){
        uint16_t* r=spr.row(y); if(!r||chordHalf(y,4)<82) continue;
        Canvas::multiply(r+40,rgb(225,120,120),150); Canvas::multiply(r+41,rgb(225,120,120),70);
      }
    }
  }

  // ── Ink strokes ────────────────────────────────────────────────────
  static float PX[128], PY[128];
  static void inkPoly(int n,float w,uint32_t col,bool taper=true){
    for(int i=0;i+1<n;i++){
      float t0=(float)i/(n-1), t1=(float)(i+1)/(n-1);
      float r0=w*0.5f*(taper?0.5f+0.5f*sinf(3.14159f*t0):1.0f);
      float r1=w*0.5f*(taper?0.5f+0.5f*sinf(3.14159f*t1):1.0f);
      spr.drawWedgeLine(lroundf(PX[i]),lroundf(PY[i]),lroundf(PX[i+1]),lroundf(PY[i+1]),
                        r0<0.35f?0.35f:r0,r1<0.35f?0.35f:r1,col);
    }
  }
  static void inkLine(float x0,float y0,float x1,float y1,float w,uint32_t col,uint32_t sd){
    float dx=x1-x0, dy=y1-y0, len=sqrtf(dx*dx+dy*dy); if(len<0.5f) return;
    float ux=dx/len, uy=dy/len;
    x0-=ux*1.2f; y0-=uy*1.2f; x1+=ux*1.2f; y1+=uy*1.2f;   // hand-drawn overshoot
    int n=constrain((int)(len/8)+2,2,24);
    float bow=0.9f*noise1(sd*0.37f,sd);
    for(int i=0;i<n;i++){
      float t=(float)i/(n-1), off=bow*sinf(3.14159f*t)+0.35f*noise1(t*4.0f,sd+3);
      PX[i]=x0+(x1-x0)*t-uy*off; PY[i]=y0+(y1-y0)*t+ux*off;
    }
    inkPoly(n,w,col);
  }
  static void inkCircle(float cx,float cy,float r,float w,uint32_t col,uint32_t sd,float extra=22){
    int n=constrain((int)(r*0.55f)+8,10,96);
    float a0=hashf(sd,1)*360.0f, sweep=360.0f+extra;
    for(int i=0;i<n;i++){
      float t=(float)i/(n-1), a=(a0+sweep*t)*DEG_TO_RAD;
      float rr=r*(1.0f+0.014f*noise1(t*5.0f,sd))+0.6f*t;   // slight spiral: the end doesn't meet the start
      PX[i]=cx+cosf(a)*rr; PY[i]=cy+sinf(a)*rr*0.985f;
    }
    inkPoly(n,w,col);
  }
  static void inkRect(float x,float y,float w,float h,float pen,uint32_t col,uint32_t sd){
    inkLine(x,y,x+w,y,pen,col,sd); inkLine(x+w,y,x+w,y+h,pen,col,sd+1);
    inkLine(x+w,y+h,x,y+h,pen,col,sd+2); inkLine(x,y+h,x,y,pen,col,sd+3);
  }

  // ── Watercolour ────────────────────────────────────────────────────
  // The wash's ragged edges come from noise that depends only on the angle (inner/outer edge) or only on
  // the radius (start/end edge): tabulate it once per call instead of 4 noise evaluations per pixel.
  static float WA_RI[182], WA_RO[182], WA_TS[132], WA_TE[132], WA_N[300];
  static inline float lut(const float* L,float i,int n){ int k=(int)i; if(k<0) return L[0]; if(k>=n-1) return L[n-1]; float f=i-k; return L[k]+(L[k+1]-L[k])*f; }
  static void washArc(float rIn,float rOut,float a0,float sweep,uint32_t pig,uint32_t sd,float strength=1){
    if(sweep<0.5f) return;
    const float d0=rIn-4;                              // (re-tabulated every call: ~300 noise samples vs ~20 000 pixels)
    for(int k=0;k<182;k++){ float t=k*2.0f; WA_RI[k]=rIn+1.8f*noise1(t*0.06f,sd); WA_RO[k]=rOut+2.2f*noise1(t*0.05f,sd+7); }
    for(int k=0;k<132;k++){ float d=d0+k*0.5f; WA_TS[k]=1.0f+1.0f*noise1(d*0.25f,sd+5); WA_TE[k]=sweep+2.5f*noise1(d*0.25f,sd+3); }
    for(int k=0;k<300;k++) WA_N[k]=noise1(k*0.25f,sd+11);
    spr.shadeRing(120,120,rOut+3,rIn-3,[&](uint16_t* p,int x,int y,float dx,float dy,float d){
      float t=fastAtan2Deg(dy,dx)-a0; while(t<0) t+=360;
      float ri=lut(WA_RI,t*0.5f,182), ro=lut(WA_RO,t*0.5f,182);
      if(d<ri-1.2f||d>ro+1.2f) return;                                   // radially outside: done
      float di=(d-d0)*2.0f;
      float ts=lut(WA_TS,di,132), te=lut(WA_TE,di,132);
      float er=min(d-ri,ro-d), ea=min(t-ts,te-t)*d*0.01745f, e=min(er,ea);
      if(e<-1) return;
      float cov=clamp01(e+0.5f);
      float a=0.40f+0.12f*(grainAt(x,y)*(1.0f/32))+(e<2.4f?0.32f*(1-e*(1.0f/2.4f)):0)+0.06f*lut(WA_N,(t*0.15f+d*0.1f)*4.0f,300);
      Canvas::multiply(p,pig,(int)(cov*a*strength*256));
    });
  }
  static float WB_E[182];
  static void washBlob(float cx,float cy,float rx,float ry,uint32_t pig,uint32_t sd,float strength=1){
    for(int k=0;k<182;k++) WB_E[k]=1.0f+0.08f*noise1((k*2.0f-180.0f)*0.05f,sd);
    const float irx=1.0f/rx, iry=1.0f/ry;
    spr.shadeRect((int)(cx-rx-4),(int)(cy-ry-4),(int)(2*rx+9),(int)(2*ry+9),[&](uint16_t* p,int x,int y){
      float dx=(x-cx)*irx, dy=(y-cy)*iry, d2=dx*dx+dy*dy;
      if(d2>1.25f*1.25f) return;                                         // well outside the blob
      float d=fsqrt(d2);
      float a=fastAtan2Deg(dy,dx), edge=lut(WB_E,(a+180.0f)*0.5f,182);
      float e=(edge-d)*min(rx,ry); if(e<-1) return;
      float al=0.38f+0.1f*(grainAt(x,y)*(1.0f/32))+(e<2.2f?0.3f*(1-e*(1.0f/2.2f)):0);
      Canvas::multiply(p,pig,(int)(clamp01(e+0.5f)*al*strength*256));
    });
  }

  // ── Hand-drawn stroke font (digits & symbols) ──────────────────────
  // Units: x 0..4, y 0..7 (top→bottom), ×10. 127 = pen up.
  static const int8_t G1[]={8,14,24,0,24,70};
  static const int8_t G2[]={3,15,10,4,21,0,32,3,39,13,37,27,26,42,2,70,41,70};
  static const int8_t G3[]={3,9,14,1,27,0,37,8,37,22,27,32,16,34,127,127,28,35,39,44,40,57,32,67,20,70,9,68,1,60};
  static const int8_t G4[]={31,70,31,0,0,49,42,49};
  static const int8_t G5[]={38,0,9,0,5,31,17,26,29,27,38,36,40,50,33,65,20,70,8,68,0,60};
  static const int8_t G6[]={34,4,23,0,11,6,3,21,0,43,3,61,15,70,28,69,37,60,39,48,32,38,20,34,9,38,1,48};
  static const int8_t G7[]={0,1,40,0,29,23,18,50,15,70};
  static const int8_t G8[]={20,34,7,26,4,12,12,2,28,1,36,11,33,26,20,34,4,44,0,58,10,69,30,69,39,58,35,44,20,34};
  static const int8_t G9[]={38,26,30,35,18,37,6,32,0,20,4,6,16,0,28,1,37,10,40,26,38,48,32,63,20,70,7,67};
  static const int8_t GMIN[]={5,38,33,36};
  static const int8_t GPLUS[]={3,37,37,37,127,127,20,20,20,54};
  static const int8_t GSLASH[]={36,0,4,70};
  static const int8_t GCOMMA[]={12,64,7,78};
  static const int8_t GTILDE[]={0,42,8,34,18,36,26,43,35,44,42,36};
  static const int8_t GPCT[]={4,7,9,2,15,6,15,13,10,19,4,16,4,9,127,127,38,0,2,70,127,127,27,53,33,48,39,52,39,60,33,65,27,62,27,55};
  struct Glyph { const int8_t* pts; uint8_t n; uint8_t adv; uint8_t kind; };   // kind: 0 strokes, 1 ellipse, 2 dot, 3 colon
  static bool glyph(char c,Glyph& g){
    switch(c){
      case '0': g={nullptr,0,50,1}; return true;
      case '1': g={G1,sizeof(G1)/2,40,0}; return true;
      case '2': g={G2,sizeof(G2)/2,50,0}; return true;
      case '3': g={G3,sizeof(G3)/2,50,0}; return true;
      case '4': g={G4,sizeof(G4)/2,50,0}; return true;
      case '5': g={G5,sizeof(G5)/2,50,0}; return true;
      case '6': g={G6,sizeof(G6)/2,50,0}; return true;
      case '7': g={G7,sizeof(G7)/2,50,0}; return true;
      case '8': g={G8,sizeof(G8)/2,50,0}; return true;
      case '9': g={G9,sizeof(G9)/2,50,0}; return true;
      case '-': g={GMIN,sizeof(GMIN)/2,43,0}; return true;
      case '+': g={GPLUS,sizeof(GPLUS)/2,46,0}; return true;
      case '/': g={GSLASH,sizeof(GSLASH)/2,44,0}; return true;
      case ',': g={GCOMMA,sizeof(GCOMMA)/2,22,0}; return true;
      case '~': g={GTILDE,sizeof(GTILDE)/2,50,0}; return true;
      case '%': g={GPCT,sizeof(GPCT)/2,50,0}; return true;
      case '.': g={nullptr,0,22,2}; return true;
      case ':': g={nullptr,0,22,3}; return true;
      case ' ': g={nullptr,0,25,4}; return true;
      default: return false;
    }
  }
  static const lgfx::IFont* scriptFor(float s){
    return s>=3.6f?(const lgfx::IFont*)&fonts::Yellowtail_32:s>=2.1f?(const lgfx::IFont*)&fonts::Satisfy_24:(const lgfx::IFont*)&fonts::FreeSerifItalic9pt7b;
  }
  static float charW(char c,float s){
    Glyph g; if(glyph(c,g)) return g.adv*s/10.0f;
    spr.setFont(scriptFor(s)); char b[2]={c,0}; return spr.textWidth(b);
  }
  static float textW(const String& str,float s){ float w=0; for(unsigned i=0;i<str.length();i++) w+=charW(str[i],s); return w; }
  // Draw mixed text: stroke digits/symbols + script letters. align: 0 left, 1 centre, 2 right.
  // y = vertical centre of the digit height.
  static void hand(const String& str,float x,float y,float s,uint32_t col,int align=1,float pen=0,uint32_t sd=0){
    if(pen<=0) pen=max(1.0f,s*0.42f);
    float w=textW(str,s); if(align==1) x-=w/2; else if(align==2) x-=w;
    float top=y-3.5f*s;
    for(unsigned ci=0;ci<str.length();ci++){
      char c=str[ci]; Glyph g; uint32_t cs=sd+ci*13u;
      if(!glyph(c,g)){
        spr.setFont(scriptFor(s)); spr.setTextDatum(textdatum_t::baseline_left); spr.setTextColor(col);
        char b[2]={c,0}; spr.drawString(b,(int)x,(int)(top+7*s)); x+=charW(c,s); continue;
      }
      auto P=[&](float ux,float uy,int k,float& ox,float& oy){
        ux+=0.12f*noise1(k*0.9f,cs); uy+=0.12f*noise1(k*0.9f+5,cs);
        ox=x+(ux+(7-uy)*0.10f)*s; oy=top+uy*s;
      };
      if(g.kind==1){   // 0: hand-drawn ellipse with overlap
        int n=18; for(int i=0;i<n;i++){ float a=(-100+(380.0f*i)/(n-1))*DEG_TO_RAD; P(2+2*cosf(a),3.5f+3.5f*sinf(a),i,PX[i],PY[i]); }
        inkPoly(n,pen,col);
      } else if(g.kind==2||g.kind==3){
        float ox,oy; P(1.0f,6.7f,0,ox,oy); spr.fillSmoothCircle(lroundf(ox),lroundf(oy),max(1,(int)(pen*0.75f)),col);
        if(g.kind==3){ P(1.0f,2.6f,1,ox,oy); spr.fillSmoothCircle(lroundf(ox),lroundf(oy),max(1,(int)(pen*0.75f)),col); }
      } else if(g.kind==0){
        int n=0;
        for(int i=0;i<g.n;i++){
          if(g.pts[i*2]==127){ if(n>1) inkPoly(n,pen,col); n=0; continue; }
          P(g.pts[i*2]/10.0f,g.pts[i*2+1]/10.0f,i,PX[n],PY[n]); n++;
        }
        if(n>1) inkPoly(n,pen,col);
      }
      x+=g.adv*s/10.0f;
    }
  }
  static float fitScale(const String& s,float want,float maxW){ float w=textW(s,want); return w>maxW?want*maxW/w:want; }
  static void script(const char* s,int x,int y,uint32_t col,textdatum_t dt=textdatum_t::middle_center,bool big=false){
    textAt(s,x,y,big?(const lgfx::IFont*)&fonts::Yellowtail_32:(const lgfx::IFont*)&fonts::Satisfy_24,col,dt);
  }
  // "ENGINE LOAD" → "Engine load" when no friendly title was given
  static String niceTitle(const char* title,const char* nice){
    if(nice) return String(nice);
    String s(title); bool first=true;
    String out; for(unsigned i=0;i<s.length();i++){ char c=s[i]; out+=(char)(first?c:tolower(c)); first=false; }
    return out;
  }

  static void pageDots(){
    int cur=curPage, total=curPages; if(total<2) return;
    int x=120-(total-1)*6;
    for(int i=0;i<total;i++){
      if(i==cur){ washBlob(x+i*12,225,4.5f,4.5f,ULTRA,seed(i),1.2f); inkCircle(x+i*12,225,3.4f,1.1f,INK,seed(40+i)); }
      else spr.fillSmoothCircle(x+i*12,225,1,PENCIL);
    }
  }

  // ── Screens ────────────────────────────────────────────────────────
  static void gauge(const GaugeSpec& g){
    paper();
    uint32_t s0=seed();
    inkCircle(120,120,113.5f,0.9f,FAINT,s0+1,40);          // pencil construction circle
    inkCircle(120,120,109,1.9f,INK,s0+2);
    float t0,t1; valueSpan(g,t0,t1);
    uint32_t pig=pigment(g.solid?g.solid:grad3(g.stops,g.pct()));
    washArc(84,101,135+270*t0,270*(t1-t0),pig,s0+3);
    // danger zone: red pencil hatching
    if(g.dangerFrac<=1||g.lowZones){
      float f0=g.lowZones?0:g.dangerFrac, f1=g.lowZones?g.dangerFrac:1;
      for(float a=135+270*f0;a<135+270*f1;a+=4.5f){
        float r=a*DEG_TO_RAD, r2=(a+5)*DEG_TO_RAD;
        inkLine(120+cosf(r)*98,120+sinf(r)*98,120+cosf(r2)*106,120+sinf(r2)*106,0.9f,CRIMSON,s0+(int)a);
      }
    }
    int n=g.ticks*g.minorPer;
    for(int i=0;i<=n;i++){
      bool major=(i%g.minorPer)==0; float a=(135+270.0f*i/n)*DEG_TO_RAD, ca=cosf(a), sa=sinf(a);
      float r0=major?95:101;
      inkLine(120+ca*r0,120+sa*r0,120+ca*106,120+sa*106,major?1.8f:0.9f,major?INK:PENCIL,s0+i*3);
    }
    for(int i=0;i<=g.ticks;i++){
      float t=(float)i/g.ticks, a=(135+270*t)*DEG_TO_RAD; char b[8];
      snprintf(b,sizeof(b),"%d",(int)roundf((g.mn+(g.mx-g.mn)*t)/g.tickDiv));
      hand(g.labels?String(g.labels[i]):String(b),120+cosf(a)*76,121+sinf(a)*76,1.55f,PENCIL,1,1.0f,s0+50+i);
    }
    // value pointer: a quick ink flick at the end of the wash
    if(g.valid){
      float a=(135+270*(g.centerZero&&g.pct()<0.5f?t0:t1))*DEG_TO_RAD;
      inkLine(120+cosf(a)*80,120+sinf(a)*80,120+cosf(a)*108,120+sinf(a)*108,2.6f,INK,s0+77);
    }
    script(niceTitle(g.title,g.nice).c_str(),120,62,INK);
    String h=g.valid?g.hero:String("--");
    float sc=fitScale(h,6.0f,150);
    uint32_t hc=g.valid?toneC(g.heroTone):PENCIL;
    hand(h,g.heroDegree?114:120,112,sc,hc,1,0,s0+90);
    if(g.heroDegree&&g.valid){ float w=textW(h,sc); inkCircle(114+w/2+7,112-3.5f*sc+5,4,1.6f,hc,s0+91,30); }
    if(g.unit&&g.unit[0]) textAt(g.unit,120,150,&fonts::FreeSerifItalic9pt7b,PENCIL);
    if(g.sub.length()){
      float ss=2.3f, w=textW(g.sub,ss);
      if(w>96){ ss*=96/w; w=96; }                       // keep it inside the dial numbers
      if(g.subTone!=T_NORM) washBlob(120,177,w/2+12,11,pigment(toneC(g.subTone)),s0+93,0.8f);
      hand(g.sub,120,176,ss,INK,1,1.1f,s0+94);
      inkLine(120-w/2-4,188,120+w/2+6,187,1.0f,PENCIL,s0+95);
    }
    if(g.hint) textAt(g.hint,120,203,&fonts::DejaVu9,PENCIL);
    pageDots();
  }

  static void info(const InfoSpec& s){
    paper(true);
    uint32_t s0=seed();
    inkCircle(120,120,112,1.6f,INK,s0+1);
    bool hasHero=s.hero.length()>0;
    String t=niceTitle(s.title,s.nice);
    script(t.c_str(),120,hasHero?44:52,INK,textdatum_t::middle_center,!hasHero);
    if(hasHero){
      float sc=fitScale(s.hero,4.4f,170);
      uint32_t hc=toneC(s.heroTone);
      if(s.heroTone!=T_NORM) washBlob(120,77,textW(s.hero,sc)/2+14,19,pigment(hc),s0+2,0.7f);
      hand(s.hero,120,77,sc,hc,1,0,s0+3);
      if(s.unit&&s.unit[0]) textAt(s.unit,120,101,&fonts::FreeSerifItalic9pt7b,PENCIL);
    }
    int top; for(int i=0;i<s.n;i++){
      int y=infoRowY(s,i,top), w=min(78,chordHalf(y,20));
      int lx=max(46,120-w);
      textAt(s.rows[i].label,lx,y,&fonts::FreeSerifItalic9pt7b,PENCIL,textdatum_t::middle_left);
      spr.setFont(&fonts::FreeSerifItalic9pt7b); int lw=spr.textWidth(s.rows[i].label.c_str());
      float room=(120+w)-(lx+lw)-8, vs=1.9f; float vw=textW(s.rows[i].value,vs); if(vw>room&&room>10) vs*=room/vw;
      hand(s.rows[i].value,120+w,y,vs,toneC(s.rows[i].tone),2,1.1f,s0+10+i*7);
    }
    int last=s.n?infoRowY(s,s.n-1,top):120;
    if(s.hint&&last<196) textAt(s.hint,120,207,&fonts::DejaVu9,PENCIL);
    pageDots();
  }

  static void speed(const CarData& d){
    paper();
    uint32_t s0=seed();
    float mph=uSpeed(d.speed_kph);   // in the display unit
    inkCircle(120,120,112,1.5f,INK,s0+1);
    washArc(106,110,135,270*clamp01(mph/SPEED_FULL),pigment(CERULEAN),s0+2,0.9f);
    hand(String((int)roundf(mph)),120,70,fitScale(String((int)roundf(mph)),7.0f,170),INK,1,0,s0+3);
    script(U_SPEED,120,106,PENCIL);
    const int carX=(240-COROLLA_W)/2, carY=122, ground=carY+COROLLA_H+1;
    washBlob(120,ground+2,COROLLA_W*0.48f,5,PAYNE,s0+4,0.8f);             // shadow
    inkLine(26,ground,214,ground+1,1.4f,INK,s0+5);
    // motion lines behind the car, longer when faster
    float len=constrain(d.speed_kph*KPH2MPH*0.5f,0.0f,34.0f);
    if(len>3) for(int i=0;i<3;i++){
      float y=carY+18+i*11, x1=carX-4-i*3+fmodf(-laneShift*0.6f+i*7,6.0f);
      inkLine(x1-len,y,x1,y,1.0f,PENCIL,s0+6+i);
    }
    draw1BPPBitmap(carX,carY,corolla_bits,COROLLA_W,COROLLA_H,INK,true);
    if(d.gear>0){ washBlob(120,203,26,9,pigment(OCHRE),s0+7,0.8f); script(ordinal(d.gear),120,201,INK); }
    pageDots();
  }

  static void shift(const CarData& d){
    static float kx=120,ky=120;
    static const float gx[]={75,75,120,120,168}, gy[]={78,162,78,162,78};
    float tx=120,ty=120; if(d.gear>=1&&d.gear<=5){ tx=gx[d.gear-1]; ty=gy[d.gear-1]; }
    if(spr.firstBand()){ kx=lerpTo(kx,tx,0.35f); ky=lerpTo(ky,ty,0.35f); }
    paper();
    uint32_t s0=seed();
    inkLine(75,120,168,120,2.2f,INK,s0+1);
    inkLine(75,78,75,162,2.2f,INK,s0+2); inkLine(120,78,120,162,2.2f,INK,s0+3); inkLine(168,78,168,120,2.2f,INK,s0+4);
    for(int i=0;i<5;i++){
      bool on=(d.gear==i+1);
      if(on) washBlob(gx[i],gy[i],17,17,pigment(ULTRA),s0+10+i,1.1f);
      inkCircle(gx[i],gy[i],15,on?2.0f:1.2f,on?INK:PENCIL,s0+20+i);
      hand(String(i+1),gx[i],gy[i],2.6f,on?INK:PENCIL,1,1.3f,s0+30+i);
    }
    inkCircle(kx,ky,6,2.2f,CRIMSON,s0+40,10);
    script(ordinal(d.gear),120,199,INK);
    char sb[28]; snprintf(sb,sizeof(sb),"%d %s   %d rpm",(int)uSpeed(d.speed_kph),U_SPEED,(int)d.rpm);
    textAt(sb,120,216,&fonts::DejaVu9,PENCIL);
    pageDots();
  }

  static void odometer(const CarData& d){
    paper();
    uint32_t s0=seed();
    inkCircle(120,120,112,1.6f,INK,s0+1);
    script("Odometer",120,58,INK,textdatum_t::middle_center,true);
    long tenths=(long)(uDist(d.odo_mi)*10.0); char b[16]; snprintf(b,sizeof(b),"%06ld%ld",(tenths/10)%1000000,tenths%10);
    const int cw=22, gap=7, x0=120-(7*cw+gap)/2;              // a decimal point before the red tenths box
    for(int i=0;i<7;i++){
      int x=x0+i*cw+(i==6?gap:0);
      if(i==6) spr.fillSmoothCircle(x-gap/2-1,116,2,INK);
      if(i==6) washBlob(x+cw/2,102,cw/2,15,pigment(CRIMSON),s0+2,0.9f);
      inkRect(x+1,86,cw-2,32,1.2f,i==6?CRIMSON:INK,s0+10+i*4);
      hand(String(b[i]),x+cw/2,102,3.0f,INK,1,1.4f,s0+50+i);
    }
    script(U_DIST_WORD,120,136,PENCIL);
    char tb[24]; snprintf(tb,sizeof(tb),"%.1f",uDist(d.trip_mi));
    script("trip",88,172,PENCIL,textdatum_t::middle_right);
    hand(tb,96,172,2.6f,INK,0,1.2f,s0+70);
    inkLine(92,186,170,185,1.0f,PENCIL,s0+71);
    pageDots();
  }

  // Sticky note
  static void toast(const char* title,const String& detail,float level){
    uint32_t s0=seed();
    spr.shadeRect(36,88,172,66,[&](uint16_t* p,int x,int y){ Canvas::multiply(p,rgb(150,140,120),70); });   // shadow
    spr.fillRect(32,84,172,66,rgb(250,233,150));
    inkRect(32,84,172,66,1.2f,rgb(150,130,70),s0+1);
    String t=niceTitle(title,nullptr);
    script(t.c_str(),118,104,INK);
    if(level>=0){
      inkRect(58,124,124,12,1.2f,INK,s0+2);
      float w=120*clamp01(level); if(w>2) washBlob(60+w/2,130,w/2,5,pigment(ULTRA),s0+3,1.3f);
    } else if(detail.length()) hand(detail,118,130,2.2f,INK,1,1.1f,s0+4);
  }
  static void alert(const char* l1,const String& l2){
    uint32_t s0=seed();
    spr.fillSmoothCircle(120,120,88,PAPER);
    washBlob(120,120,86,80,pigment(CRIMSON),s0+1,1.6f);
    inkCircle(120,120,84,2.2f,INK,s0+2);
    String t=niceTitle(l1,nullptr);
    script(t.c_str(),120,104,INK,textdatum_t::middle_center,true);
    hand(l2,120,140,2.6f,INK,1,1.3f,s0+3);
  }
  static void chip(const char* text){
    spr.setFont(&fonts::DejaVu9); int w=spr.textWidth(text)+18;
    spr.fillSmoothRoundRect(120-w/2,32,w,16,8,PAPER);
    washBlob(120,40,w/2,8,pigment(OCHRE),seed(5),0.8f);
    textAt(text,120,40,&fonts::DejaVu9,INK);
  }
  static const StyleOps OPS={"SKETCH",gauge,info,speed,shift,odometer,toast,alert,chip,CRIMSON};
}
