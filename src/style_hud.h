#pragma once
// ═════════════════════════════════════════════════════════════════════
//  HUD — fighter-jet head-up display: phosphor-green vector lines,
//  scanlines, bracketed readouts, scrolling speed / RPM tapes.
// ═════════════════════════════════════════════════════════════════════
namespace hud {
  static const uint32_t G=rgb(80,255,150), G2=rgb(40,170,95), G3=rgb(16,80,44), AMB=rgb(255,196,64), RED=rgb(255,70,60);
  static uint32_t toneC(Tone t){
    switch(t){ case T_DIM: return G2; case T_GOOD: return G; case T_WARN: return AMB; case T_BAD: return RED; case T_ACCENT: return rgb(120,230,255); default: return G; }
  }
  static void bg(){
    if(spr.firstBand()) bgGridCompute([](int x,int y)->uint32_t{
      float dx=x-120,dy=y-120, k=clamp01(1-(dx*dx+dy*dy)/15000.0f);
      return rgb(0,(uint8_t)(6+12*k),(uint8_t)(3+6*k));
    });
    bgGridDraw();
    for(int y=spr.oy;y<spr.oy+Canvas::BAND;y+=3){       // scanlines
      uint16_t* r=spr.row(y); int h=chordHalf(y); for(int x=120-h;x<120+h;x++) Canvas::blend(r+x,0,90);
    }
  }
  static void line(int x0,int y0,int x1,int y1,uint32_t c,float w=0.6f){
    spr.drawWideLine(x0,y0,x1,y1,w+1.4f,scalec(c,0.28f)); spr.drawWideLine(x0,y0,x1,y1,w,c);
  }
  static void glowStr(const String& s,int x,int y,const lgfx::IFont* f,uint32_t c,textdatum_t dt=textdatum_t::middle_center){
    uint32_t gl=scalec(c,0.3f);
    textAt(s,x-1,y,f,gl,dt); textAt(s,x+1,y,f,gl,dt); textAt(s,x,y,f,c,dt);
  }
  // corner brackets around a box
  static void brackets(int x,int y,int w,int h,uint32_t c,int l=7){
    line(x,y,x+l,y,c); line(x,y,x,y+l,c); line(x+w,y,x+w-l,y,c); line(x+w,y,x+w,y+l,c);
    line(x,y+h,x+l,y+h,c); line(x,y+h,x,y+h-l,c); line(x+w,y+h,x+w-l,y+h,c); line(x+w,y+h,x+w,y+h-l,c);
  }
  static void pageDots(){
    int cur=curPage,total=curPages; if(total<2) return;
    int x=120-(total-1)*5;
    for(int i=0;i<total;i++){ if(i==cur) spr.fillRect(x+i*10-3,223,7,3,G); else spr.fillRect(x+i*10-1,223,3,3,G3); }
  }
  static void heroBox(const String& h,int y,uint32_t c,bool degree,int maxW=150){
    static const lgfx::IFont* const F[]={&fonts::DejaVu40,&fonts::DejaVu24,&fonts::DejaVu18};
    const lgfx::IFont* f=fitFont(h,maxW,F,3); spr.setFont(f);
    int w=spr.textWidth(h.c_str())+(degree?30:22), hh=f==&fonts::DejaVu40?40:28;
    brackets(120-w/2,y-hh/2,w,hh,G2);
    int x=degree?114:120; glowStr(h,x,y+1,f,c);
    if(degree){ int tw=spr.textWidth(h.c_str()); spr.drawCircle(x+tw/2+5,y-hh/4,3,c); }
  }
  static void gauge(const GaugeSpec& g){
    bg();
    int n=g.ticks*g.minorPer;
    for(int i=0;i<=n;i++){
      float a=(135+270.0f*i/n)*DEG_TO_RAD, ca=cosf(a), sa=sinf(a); bool major=(i%g.minorPer)==0;
      float f=(float)i/n; bool danger=g.lowZones?f<g.dangerFrac:f>=g.dangerFrac;
      uint32_t c=danger?RED:major?G:G2;
      float r0=major?97:103;
      if(major) line(120+ca*r0,120+sa*r0,120+ca*110,120+sa*110,c,0.8f);
      else spr.drawLine(120+ca*r0,120+sa*r0,120+ca*110,120+sa*110,c);
    }
    float t0,t1; valueSpan(g,t0,t1);
    aaArc(114,1.6f,135+270*t0,270*(t1-t0),g.valid?G:G3);
    if(g.valid){   // chevron pointer
      float a=(135+270*(g.centerZero&&g.pct()<0.5f?t0:t1))*DEG_TO_RAD, ca=cosf(a), sa=sinf(a), px=-sa, py=ca;
      int tx=120+ca*93, ty=120+sa*93;
      spr.fillTriangle(tx,ty,120+ca*84+px*5,120+sa*84+py*5,120+ca*84-px*5,120+sa*84-py*5,G);
    }
    spr.setFont(&fonts::DejaVu9); spr.setTextDatum(textdatum_t::middle_center); spr.setTextColor(G2);
    for(int i=0;i<=g.ticks;i++){
      float t=(float)i/g.ticks, a=(135+270*t)*DEG_TO_RAD; char b[8];
      snprintf(b,sizeof(b),"%d",(int)roundf((g.mn+(g.mx-g.mn)*t)/g.tickDiv));
      spr.drawString(g.labels?g.labels[i]:b,120+(int)(cosf(a)*76),120+(int)(sinf(a)*76));
    }
    trackedText(g.title,120,66,&fonts::DejaVu9,G2,3);
    { spr.setFont(&fonts::DejaVu9); int tw=spr.textWidth(g.title)+3*(int)strlen(g.title); int x0=120-tw/2-6;
      if(x0>66){ line(x0-12,66,x0,66,G3); line(240-x0,66,252-x0,66,G3); } }
    heroBox(g.valid?g.hero:String("--"),112,g.valid?toneC(g.heroTone):G3,g.heroDegree&&g.valid);
    if(g.unit&&g.unit[0]) trackedText(g.unit,120,144,&fonts::DejaVu9,G2,2);
    if(g.sub.length()){ spr.setFont(&fonts::DejaVu12); int sy=spr.textWidth(g.sub.c_str())>90?188:170;
      glowStr(g.sub,120,sy,&fonts::DejaVu12,g.subTone==T_NORM?AMB:toneC(g.subTone)); }
    if(g.hint) textAt(g.hint,120,206,&fonts::DejaVu9,G3);
    pageDots();
  }
  static void info(const InfoSpec& s){
    bg();
    spr.drawCircle(120,120,113,G3);
    bool hasHero=s.hero.length()>0;
    trackedText(s.title,120,hasHero?44:56,&fonts::DejaVu9,G2,3);
    if(hasHero){
      heroBox(s.hero,80,toneC(s.heroTone),s.heroDegree,170);
      if(s.unit&&s.unit[0]) trackedText(s.unit,120,104,&fonts::DejaVu9,G2,1);
    }
    int top; for(int i=0;i<s.n;i++){
      int y=infoRowY(s,i,top), w=min(82,chordHalf(y,18));
      textAt(s.rows[i].label,120-w,y,&fonts::DejaVu9,G2,textdatum_t::middle_left);
      spr.setFont(&fonts::DejaVu9); int lw=spr.textWidth(s.rows[i].label.c_str());
      spr.setFont(&fonts::DejaVu12); int vw=spr.textWidth(s.rows[i].value.c_str());
      for(int x=120-w+lw+4;x<120+w-vw-4;x+=4) spr.drawPixel(x,y+3,G3);   // leader dots
      glowStr(s.rows[i].value,120+w,y,&fonts::DejaVu12,toneC(s.rows[i].tone),textdatum_t::middle_right);
    }
    int last=s.n?infoRowY(s,s.n-1,top):120;
    if(s.hint&&last<196) textAt(s.hint,120,207,&fonts::DejaVu9,G3);
    pageDots();
  }
  // Scrolling tape: value centred at cy, ticks every `step`
  static void tape(int x,bool leftSide,float v,float step,int labelEvery,float pxPer){
    int y0=70,y1=170, cy=120;
    float first=floorf((v-(cy-y0)/pxPer)/step)*step;
    for(float t=first;t<=v+(y1-cy)/pxPer;t+=step){
      if(t<0) continue;
      int y=cy-(int)((t-v)*pxPer); if(y<y0||y>y1) continue;
      bool lab=((int)roundf(t/step))%labelEvery==0;
      int len=lab?8:4;
      spr.drawFastHLine(leftSide?x:x-len,y,len,lab?G:G2);
      if(lab){ char b[8]; snprintf(b,sizeof(b),"%d",(int)t); textAt(b,leftSide?x+11:x-11,y,&fonts::Font0,G2,leftSide?textdatum_t::middle_left:textdatum_t::middle_right); }
    }
    line(x,y0,x,y1,G3);
  }
  static void speed(const CarData& d){
    bg();
    float mph=uSpeed(d.speed_kph);   // in the display unit
    tape(40,true,mph,5,2,2.2f);
    tape(200,false,d.rpm/100.0f,5,2,1.6f);
    trackedText(U_SPEED_CAP,120,70,&fonts::DejaVu9,G2,3);
    static const lgfx::IFont* const F[]={&fonts::DejaVu56,&fonts::DejaVu40};
    String s=String((int)roundf(mph));
    const lgfx::IFont* f=fitFont(s,100,F,2); spr.setFont(f); int w=max(80,spr.textWidth(s.c_str())+20);
    brackets(120-w/2,96,w,48,G2,9);
    glowStr(s,120,121,f,G);
    trackedText("RPMx100",200,62,&fonts::Font0,G3,0);
    if(TRANSMISSION_MANUAL){ char gb[16]; snprintf(gb,sizeof(gb),d.gear>0?"GEAR %d":"NEUTRAL",d.gear);
      glowStr(gb,120,166,&fonts::DejaVu12,AMB); }
    // horizon ladder hint
    line(70,186,104,186,G3); line(136,186,170,186,G3);
    pageDots();
  }
  static void shift(const CarData& d){
    bg(); genericShift(d,G2,G2,G,0,G2,&fonts::DejaVu18,1.0f);
    char gb[16]; snprintf(gb,sizeof(gb),d.gear>0?"GEAR %d":"NEUTRAL",d.gear);
    glowStr(gb,120,200,&fonts::DejaVu12,AMB);
    pageDots();
  }
  static void toast(const char* title,const String& detail,float level){
    spr.fillRect(28,92,184,56,rgb(0,10,5)); brackets(28,92,184,56,G,10);
    trackedText(title,120,108,&fonts::DejaVu12,G,2);
    if(level>=0){ int n=14, lit=(int)roundf(clamp01(level)*n); for(int i=0;i<n;i++) spr.fillRect(50+i*10,126,7,9,i<lit?G:G3); }
    else if(detail.length()) textAt(detail,120,131,&fonts::DejaVu9,G2);
  }
  static void alert(const char* l1,const String& l2){
    bool on=(frameMs/300)%2;
    spr.fillRect(22,86,196,68,rgb(30,0,0)); brackets(22,86,196,68,on?RED:rgb(120,20,20),12);
    glowStr(l1,120,108,&fonts::DejaVu18,RED); textAt(l2,120,134,&fonts::DejaVu12,AMB);
  }
  static void chip(const char* text){
    spr.setFont(&fonts::Font0); int w=spr.textWidth(text)+16;
    brackets(120-w/2,34,w,13,G2,4); textAt(text,120,41,&fonts::Font0,G);
  }
  static const StyleOps OPS={"HUD",gauge,info,speed,shift,nullptr,toast,alert,chip,AMB};
}
