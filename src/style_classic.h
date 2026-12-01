#pragma once
// ═════════════════════════════════════════════════════════════════════
//  CLASSIC — analog gauges: chrome bezel, white ticks, orange needle,
//  mechanical drum odometer.
// ═════════════════════════════════════════════════════════════════════
namespace classic {
  static const uint32_t WHITE=rgb(245,245,240), GREY=rgb(150,150,150), DIM=rgb(70,70,72);
  static const uint32_t NEEDLE=rgb(255,96,24), AMBER=rgb(255,170,40), REDZ=rgb(220,30,30);

  static void face(){
    if(spr.firstBand()){
      bgGridCompute([](int x,int y)->uint32_t{
        float dx=x-120,dy=y-108, d=sqrtf(dx*dx+dy*dy)/125.0f, k=1-0.8f*d*d; if(k<0) k=0;
        return rgb(6+28*k,6+28*k,8+30*k);
      });
    }
    bgGridDraw();
    // brushed-chrome bezel
    const float c2p=cosf(2*35*DEG_TO_RAD), s2p=sinf(2*35*DEG_TO_RAD);
    spr.shadeRing(120,120,120,108,[&](uint16_t* p,int,int,float dx,float dy,float d){
      if(d<109){ float k=clamp01(d-107.0f); Canvas::blend(p,0,(int)((1-fabsf(k-0.5f)*2)*150)); return; }
      float cov=clamp01(119.8f-d);
      float ux=dx/d, uy=dy/d;
      float sheen=(ux*ux-uy*uy)*c2p+2*ux*uy*s2p;          // two highlight lobes
      float prof=(d-109)/10.8f, bev=1.0f-fabsf(prof-0.4f)*1.3f;
      float v=55+150*(0.5f+0.5f*sheen)*(0.55f+0.45f*bev);
      if(prof<0.12f) v*=0.55f;                             // inner shadow lip
      Canvas::blend(p,rgb(v,v,v+8>255?255:v+8),(int)(cov*256));
    });
  }

  static float angleOf(float pct){ return (135+270*pct)*DEG_TO_RAD; }

  static void scale(const GaugeSpec& g){
    // warning / redline bands
    auto band=[&](float f0,float f1,uint32_t c){
      if(f0>1) return; spr.fillArc(120,120,106,100,135+270*f0,135+270*(f1>1?1:f1),c);
    };
    band(g.warnFrac,g.dangerFrac,AMBER); band(g.dangerFrac,1,REDZ);
    int n=g.ticks*g.minorPer;
    for(int i=0;i<=n;i++){
      float a=angleOf((float)i/n), ca=cosf(a), sa=sinf(a);
      bool major=(i%g.minorPer)==0;
      float r0=major?92:100;
      spr.drawWideLine(120+(int)(ca*r0),120+(int)(sa*r0),120+(int)(ca*106),120+(int)(sa*106),
                       major?1.4f:0.6f,major?WHITE:GREY);
    }
    spr.setFont(&fonts::FreeSansBold9pt7b); spr.setTextDatum(textdatum_t::middle_center); spr.setTextColor(WHITE);
    for(int i=0;i<=g.ticks;i++){
      float t=(float)i/g.ticks, a=angleOf(t), v=(g.mn+(g.mx-g.mn)*t)/g.tickDiv;
      char b[8]; snprintf(b,sizeof(b),"%d",(int)roundf(v));
      spr.drawString(g.labels?g.labels[i]:b,120+(int)(cosf(a)*78),121+(int)(sinf(a)*78));
    }
  }

  static void needle(float pct){
    float a=angleOf(clamp01(pct)), ca=cosf(a), sa=sinf(a);
    int tx=120+(int)(ca*101), ty=120+(int)(sa*101), bx=120-(int)(ca*20), by=120-(int)(sa*20);
    spr.drawWedgeLine(bx+3,by+4,tx+3,ty+4,3.4f,1.2f,rgb(0,0,0));   // shadow
    spr.drawWedgeLine(bx,by,tx,ty,3.4f,1.0f,NEEDLE);
    spr.fillSmoothCircle(120,120,12,rgb(58,58,62));
    spr.fillSmoothCircle(120,120,9,rgb(20,20,22));
    spr.fillSmoothCircle(117,117,3,rgb(90,90,96));
  }

  static uint32_t toneC(Tone t){
    switch(t){ case T_DIM: return GREY; case T_GOOD: return rgb(120,230,120); case T_WARN: return AMBER;
               case T_BAD: return rgb(255,70,50); case T_ACCENT: return NEEDLE; default: return WHITE; }
  }
  static void window(const String& s,int y,bool degree,uint32_t col=WHITE){
    spr.setFont(&fonts::FreeSansBold12pt7b); int w=spr.textWidth(s.c_str())+(degree?30:18); if(w<60) w=60;
    spr.fillSmoothRoundRect(120-w/2,y-15,w,30,7,rgb(52,52,56));
    spr.fillSmoothRoundRect(120-w/2+2,y-13,w-4,26,6,rgb(4,4,6));
    int x=degree?115:120; textAt(s,x,y+1,&fonts::FreeSansBold12pt7b,col);
    if(degree){ int tw=spr.textWidth(s.c_str()); degreeRing(x+tw/2+6,y-6,3.5f,col); }
  }

  static void pageDots(){
    int cur=curPage, total=curPages; if(total<2) return;
    int x=120-(total-1)*5;
    for(int i=0;i<total;i++) spr.fillSmoothCircle(x+i*10,226,2,i==cur?AMBER:DIM);
  }

  static void gaugeScreen(const GaugeSpec& g){
    face(); scale(g);
    textAt(g.title,120,80,&fonts::FreeSans9pt7b,GREY);
    needle(g.pct());
    window(g.valid?g.hero:String("--"),156,g.valid&&g.heroDegree,g.valid?toneC(g.heroTone):GREY);
    String line=g.sub.length()?g.sub:String(g.hint?g.hint:"");
    if(line.length()) textAt(line,120,194,&fonts::FreeSans9pt7b,g.subTone==T_NORM?AMBER:toneC(g.subTone));
    pageDots();
  }

  // mechanical odometer drum; last digit inverted when tenths=true
  static void drum(const String& digits,int cy,int cw,int ch,bool tenths,const lgfx::IFont* f){
    int n=digits.length(), w=n*cw+(n-1)*2, x0=120-w/2;
    spr.fillSmoothRoundRect(x0-4,cy-ch/2-4,w+8,ch+8,5,rgb(52,52,56));
    for(int i=0;i<n;i++){
      int x=x0+i*(cw+2), y0=cy-ch/2; bool inv=tenths&&i==n-1;
      spr.shadeRect(x,y0,cw,ch,[&](uint16_t* p,int,int y){
        float k=sinf(3.14159f*(y-y0+0.5f)/ch); int v=inv?(int)(120+120*k):(int)(4+30*k);
        *p=Canvas::pack(v,v,v);
      });
      textAt(String(digits[i]),x+cw/2,cy+1,f,inv?rgb(10,10,10):WHITE);
    }
  }
  static String odoDigits(double mi,int whole){
    long tenths=(long)(mi*10.0); char b[16];
    snprintf(b,sizeof(b),"%0*ld%ld",whole,(tenths/10)%(long)pow(10,whole),tenths%10);
    return String(b);
  }

  static void speedometer(const CarData& d){
    float mph=uSpeed(d.speed_kph);   // in the display unit
    GaugeSpec g; g.mn=0; g.mx=SPEED_FULL; g.ticks=6; g.minorPer=4;
    face(); scale(g);
    textAt(U_SPEED_CAP,120,80,&fonts::FreeSans9pt7b,GREY);
    needle(mph/SPEED_FULL);
    drum(odoDigits(uDist(d.odo_mi),6),153,13,20,true,&fonts::FreeSansBold9pt7b);
    char tb[20]; snprintf(tb,sizeof(tb),"TRIP %.1f",uDist(d.trip_mi));
    textAt(tb,120,182,&fonts::FreeSans9pt7b,GREY);
    pageDots();
  }

  static void odometer(const CarData& d){
    face();
    textAt("ODOMETER",120,72,&fonts::FreeSans9pt7b,GREY);
    drum(odoDigits(uDist(d.odo_mi),6),104,21,32,true,&fonts::FreeSansBold12pt7b);
    textAt("TRIP",120,146,&fonts::FreeSans9pt7b,GREY);
    drum(odoDigits(uDist(d.trip_mi),4),172,15,22,true,&fonts::FreeSansBold9pt7b);
    textAt("resets on power cycle",120,203,&fonts::Font0,DIM);
    pageDots();
  }

  static void shiftPattern(const CarData& d){
    static float kx=120,ky=120;
    static const float gx[]={75,75,120,120,168}, gy[]={78,162,78,162,78};
    float tx=120,ty=120; if(d.gear>=1&&d.gear<=5){ tx=gx[d.gear-1]; ty=gy[d.gear-1]; }
    if(spr.firstBand()){ kx=lerpTo(kx,tx,0.35f); ky=lerpTo(ky,ty,0.35f); }
    face();
    uint32_t rail=rgb(95,95,100);
    spr.drawWideLine(75,120,168,120,3.0f,rail);
    spr.drawWideLine(75,78,75,162,3.0f,rail); spr.drawWideLine(120,78,120,162,3.0f,rail);
    spr.drawWideLine(168,78,168,120,3.0f,rail);
    for(int i=0;i<5;i++){
      bool on=(d.gear==i+1);
      spr.fillSmoothCircle(gx[i],gy[i],16,on?NEEDLE:rgb(30,30,33));
      spr.fillSmoothCircle(gx[i],gy[i],14,on?NEEDLE:rgb(14,14,16));
      textAt(String(i+1),gx[i],gy[i]+1,&fonts::FreeSansBold12pt7b,on?rgb(10,10,10):WHITE);
    }
    spr.fillSmoothCircle((int)kx+2,(int)ky+3,10,rgb(0,0,0));
    spr.fillSmoothCircle((int)kx,(int)ky,10,rgb(160,160,166));
    spr.fillSmoothCircle((int)kx,(int)ky,8,rgb(24,24,26));
    spr.fillSmoothCircle((int)kx-3,(int)ky-3,2,rgb(120,120,126));
    textAt(d.gear>0?String(String("GEAR ")+d.gear):String("NEUTRAL"),120,198,&fonts::FreeSansBold9pt7b,AMBER);
    char sb[28]; snprintf(sb,sizeof(sb),"%d %s  %d rpm",(int)uSpeed(d.speed_kph),U_SPEED,(int)d.rpm);
    textAt(sb,120,214,&fonts::Font0,GREY);
    pageDots();
  }

  // Engraved instrument plate: label / value rows
  static void infoScreen(const InfoSpec& s){
    face();
    bool hasHero=s.hero.length()>0;
    textAt(s.title,120,hasHero?52:60,&fonts::FreeSans9pt7b,GREY);
    if(hasHero) window(s.hero,84,s.heroDegree,toneC(s.heroTone));
    int top; for(int i=0;i<s.n;i++){
      int y=infoRowY(s,i,top), w=min(80,chordHalf(y,22));
      spr.setFont(&fonts::Font2); int lw=spr.textWidth(s.rows[i].label.c_str());
      spr.setFont(&fonts::FreeSansBold9pt7b); int vw=spr.textWidth(s.rows[i].value.c_str());
      textAt(s.rows[i].label,120-w,y,&fonts::Font2,GREY,textdatum_t::middle_left);
      textAt(s.rows[i].value,120+w,y,lw+vw+10>2*w?(const lgfx::IFont*)&fonts::Font2:(const lgfx::IFont*)&fonts::FreeSansBold9pt7b,toneC(s.rows[i].tone),textdatum_t::middle_right);
    }
    int last=s.n?infoRowY(s,s.n-1,top):120;
    if(s.hint&&last<196) textAt(s.hint,120,207,&fonts::Font0,DIM);
    pageDots();
  }
  static void toast(const char* title,const String& detail,float level){
    spr.fillSmoothRoundRect(26,94,188,52,9,rgb(150,150,156));
    spr.fillSmoothRoundRect(28,96,184,48,8,rgb(8,8,10));
    textAt(title,120,110,&fonts::FreeSansBold9pt7b,AMBER);
    if(level>=0){
      int n=10, lit=(int)roundf(clamp01(level)*n);
      for(int i=0;i<n;i++) spr.fillRect(66+i*11,126,8,8,i<lit?AMBER:DIM);
    } else if(detail.length()) textAt(detail,120,130,&fonts::FreeSans9pt7b,WHITE);
  }
  static void alert(const char* l1,const String& l2){
    spr.fillSmoothCircle(120,120,80,rgb(150,150,156));
    spr.fillSmoothCircle(120,120,77,rgb(150,14,10));
    textAt(l1,120,108,&fonts::FreeSansBold12pt7b,WHITE);
    textAt(l2,120,136,&fonts::FreeSans9pt7b,WHITE);
  }
  static void chip(const char* text){
    spr.setFont(&fonts::Font0); int w=spr.textWidth(text)+16;
    spr.fillSmoothRoundRect(120-w/2,34,w,13,6,rgb(30,30,33)); textAt(text,120,41,&fonts::Font0,AMBER);
  }
  static const StyleOps OPS={"CLASSIC",gaugeScreen,infoScreen,speedometer,shiftPattern,odometer,toast,alert,chip,rgb(255,40,20)};
}
