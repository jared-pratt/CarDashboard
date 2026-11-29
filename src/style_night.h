#pragma once
// ═════════════════════════════════════════════════════════════════════
//  NIGHT — deep red on black, thin lines, nothing bright. Keeps your
//  night vision; pair it with a low brightness level (hold BTN1).
// ═════════════════════════════════════════════════════════════════════
namespace night {
  static const uint32_t R=rgb(230,36,18), R2=rgb(140,22,10), R3=rgb(52,8,4), AMB=rgb(230,110,30);
  static uint32_t toneC(Tone t){
    switch(t){ case T_DIM: return R2; case T_WARN: case T_ACCENT: return AMB; case T_BAD: return rgb(255,60,40); default: return R; }
  }
  static void pageDots(){
    int cur=curPage,total=curPages; if(total<2) return;
    int x=120-(total-1)*5;
    for(int i=0;i<total;i++) spr.fillSmoothCircle(x+i*10,225,i==cur?2:1,i==cur?R:R3);
  }
  static void gauge(const GaugeSpec& g){
    spr.fillScreen(0);
    aaArc(106,2,135,270,R3);
    float t0,t1; valueSpan(g,t0,t1);
    aaArc(106,3.2f,135+270*t0,270*(t1-t0),g.valid?(g.heroTone==T_BAD?rgb(255,60,40):R):R3);
    if(g.dangerFrac<=1){ float f0=g.lowZones?0:g.dangerFrac, f1=g.lowZones?g.dangerFrac:1; aaArc(114,1,135+270*f0,270*(f1-f0),R2); }
    spr.setFont(&fonts::DejaVu9); spr.setTextDatum(textdatum_t::middle_center); spr.setTextColor(R2);
    for(int i=0;i<=g.ticks;i++){
      float t=(float)i/g.ticks, a=(135+270*t)*DEG_TO_RAD; char b[8];
      snprintf(b,sizeof(b),"%d",(int)roundf((g.mn+(g.mx-g.mn)*t)/g.tickDiv));
      spr.drawString(g.labels?g.labels[i]:b,120+(int)(cosf(a)*88),120+(int)(sinf(a)*88));
    }
    trackedText(g.title,120,68,&fonts::DejaVu9,R2,2);
    static const lgfx::IFont* const F[]={&fonts::DejaVu56,&fonts::DejaVu40,&fonts::DejaVu24};
    String h=g.valid?g.hero:String("--");
    const lgfx::IFont* f=fitFont(h,150,F,3); spr.setFont(f); int w=spr.textWidth(h.c_str());
    uint32_t hc=g.valid?toneC(g.heroTone):R3;
    int x=g.heroDegree?114:120; textAt(h,x,116,f,hc);
    if(g.heroDegree&&g.valid) degreeRing(x+w/2+7,100,4.5f,hc);
    if(g.unit&&g.unit[0]) textAt(g.unit,120,150,&fonts::DejaVu12,R2);
    if(g.sub.length()){ spr.setFont(&fonts::DejaVu12); int sy=spr.textWidth(g.sub.c_str())>90?190:176;
      textAt(g.sub,120,sy,&fonts::DejaVu12,g.subTone==T_NORM?R:toneC(g.subTone)); }
    if(g.hint) textAt(g.hint,120,206,&fonts::DejaVu9,R3);
    pageDots();
  }
  static void info(const InfoSpec& s){
    spr.fillScreen(0);
    bool hasHero=s.hero.length()>0;
    trackedText(s.title,120,hasHero?46:56,&fonts::DejaVu9,R2,2);
    if(hasHero){
      static const lgfx::IFont* const F[]={&fonts::DejaVu40,&fonts::DejaVu24,&fonts::DejaVu18};
      textAt(s.hero,120,80,fitFont(s.hero,170,F,3),toneC(s.heroTone));
      if(s.unit&&s.unit[0]) textAt(s.unit,120,104,&fonts::DejaVu9,R2);
    }
    int top; for(int i=0;i<s.n;i++){
      int y=infoRowY(s,i,top), w=min(82,chordHalf(y,18));
      const lgfx::IFont* f=rowFont(s.rows[i].label,s.rows[i].value,w,&fonts::DejaVu12,&fonts::DejaVu9);
      textAt(s.rows[i].label,120-w,y,f,R2,textdatum_t::middle_left);
      textAt(s.rows[i].value,120+w,y,f,toneC(s.rows[i].tone),textdatum_t::middle_right);
    }
    int last=s.n?infoRowY(s,s.n-1,top):120;
    if(s.hint&&last<196) textAt(s.hint,120,207,&fonts::DejaVu9,R3);
    pageDots();
  }
  static void shift(const CarData& d){
    spr.fillScreen(0); genericShift(d,R3,R2,R,0,R2,&fonts::DejaVu18,1.2f);
    textAt(ordinal(d.gear),120,200,&fonts::DejaVu12,R); pageDots();
  }
  static void toast(const char* title,const String& detail,float level){
    spr.fillSmoothRoundRect(30,94,180,52,10,rgb(20,2,0)); spr.drawRoundRect(30,94,180,52,10,R2);
    trackedText(title,120,110,&fonts::DejaVu12,R,2);
    if(level>=0){ spr.drawRoundRect(60,126,120,8,4,R2); int w=(int)(116*clamp01(level)); if(w>3) spr.fillRoundRect(62,128,w,4,2,R); }
    else if(detail.length()) textAt(detail,120,131,&fonts::DejaVu9,R2);
  }
  static void alert(const char* l1,const String& l2){
    spr.fillSmoothCircle(120,120,78,rgb(60,4,0)); spr.drawCircle(120,120,78,R);
    textAt(l1,120,108,&fonts::DejaVu18,rgb(255,70,40)); textAt(l2,120,134,&fonts::DejaVu12,AMB);
  }
  static void chip(const char* text){ textAt(text,120,40,&fonts::DejaVu9,R2); }
  static const StyleOps OPS={"NIGHT",gauge,info,nullptr,shift,nullptr,toast,alert,chip,R};
}
