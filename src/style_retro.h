#pragma once
// ═════════════════════════════════════════════════════════════════════
//  RETROWAVE — the original CarCoach look. The 12 original screens keep
//  their hand-built layouts; newer screens use the generic renderers below.
// ═════════════════════════════════════════════════════════════════════
static void drawDialLabels(int cx, int cy, int radius, float minVal, float maxVal, int steps,
                           const char* suffix, uint32_t col,
                           float startDeg=135.0f, float sweepDeg=270.0f){
  spr.setTextDatum(textdatum_t::middle_center); spr.setTextSize(1); spr.setTextColor(col);
  for(int i=0;i<=steps;i++){
    float t=i/(float)steps, val=minVal+(maxVal-minVal)*t;
    float deg=startDeg+sweepDeg*t, rad=deg*DEG_TO_RAD;
    int x=cx+(int)(cosf(rad)*radius), y=cy+(int)(sinf(rad)*radius);
    String s=String((int)val); if(suffix&&suffix[0]) s+=suffix;
    spr.drawString(s,x,y);
  }
}
// RGB888 — LovyanGFX reads uint32_t colours as RGB888. (This used to return an
// RGB565 value in a uint32_t, which LovyanGFX misread: red was always 0.)
static uint32_t C(uint8_t r,uint8_t g,uint8_t b){return rgb(r,g,b);}
static void glowText(const String& s,int x,int y,int sz,uint32_t bright,uint32_t glow){
  spr.setTextSize(sz);spr.setTextDatum(textdatum_t::middle_center);spr.setTextColor(glow);
  for(int dx=-1;dx<=1;dx++)for(int dy=-1;dy<=1;dy++)if(dx||dy)spr.drawString(s,x+dx,y+dy);
  spr.setTextColor(bright);spr.drawString(s,x,y);
}
static void segArc(float val,float mn,float mx,int ns,float z1p,float z2p,
                   uint32_t c1,uint32_t c2,uint32_t c3,uint32_t dim,int ro=110,int ri=90){
  float pct=constrain((val-mn)/(mx-mn),0.0f,1.0f); int lit=(int)(pct*ns);
  for(int i=0;i<ns;i++){
    float a0=135.0f+(float)i/ns*270.0f+1.2f,a1=135.0f+(float)(i+1)/ns*270.0f-1.2f;
    float sp=(float)i/ns; uint32_t cl=(sp<z1p)?c1:(sp<z2p)?c2:c3;
    spr.fillArc(120,120,ro,ri,a0,a1,i<lit?cl:dim);
  }
}
static void cornerDeco(){
  uint32_t c=C(200,40,0);
  spr.drawLine(5,5,20,5,c);spr.drawLine(5,5,5,20,c);
  spr.drawLine(235,5,220,5,c);spr.drawLine(235,5,235,20,c);
  spr.drawLine(5,235,20,235,c);spr.drawLine(5,235,5,220,c);
  spr.drawLine(235,235,220,235,c);spr.drawLine(235,235,235,220,c);
}
static void modeDots(int=0,int=0){
  int cur=curPage,total=curPages; if(total<2) return;
  int sx=120-(total-1)*5;
  for(int i=0;i<total;i++) spr.fillCircle(sx+i*10,225,3,i==cur?C(230,40,0):C(60,20,20));
}

// Center scene
static float laneShift=0.0f; static uint32_t lastSceneTick=0;
static void updateCenterSceneMotion(float speed_kph){
  uint32_t now=millis();
  float dt=(lastSceneTick==0)?0.033f:(now-lastSceneTick)/1000.0f;
  lastSceneTick=now;
  laneShift-=speed_kph*0.621371f*5.0f*dt;
  while(laneShift<-30.0f)laneShift+=30.0f;
  while(laneShift>30.0f)laneShift-=30.0f;
}
struct Pt{int16_t x,y;};
template<size_t N>
static void drawPolyline(const Pt(&pts)[N],int ox,int oy,float s,uint32_t col){
  for(size_t i=0;i+1<N;++i){
    spr.drawLine(ox+(int)(pts[i].x*s),oy+(int)(pts[i].y*s),
                 ox+(int)(pts[i+1].x*s),oy+(int)(pts[i+1].y*s),col);
  }
}
static void drawPerspectiveGrid(int horizonY){
  spr.drawFastHLine(0,horizonY,240,C(255,0,0));
  for(int i=1;i<=6;i++){
    float t=(float)i/6.0f; int y=horizonY+(int)((239-horizonY)*t*t);
    uint8_t g=(uint8_t)max(0,(int)(40-t*20));
    spr.drawFastHLine(0,y,240,C(255,g,0));
  }
  float spacing=30.0f,offset=fmodf(laneShift,spacing);
  if(offset>0)offset-=spacing;
  for(float bx=offset;bx<240.0f+spacing;bx+=spacing){
    float tx=120.0f+(bx-120.0f)*0.25f;
    spr.drawLine((int)bx,239,(int)tx,horizonY,C(255,0,0));
  }
}
static void draw1BPPBitmap(int x,int y,const uint8_t* data,int w,int h,uint32_t color,bool flipX=false){
  int bpr=(w+7)/8;
  for(int yy=0;yy<h;yy++){
    for(int xb=0;xb<bpr;xb++){
      uint8_t b=pgm_read_byte(&data[yy*bpr+xb]); if(!b)continue;
      for(int bit=0;bit<8;bit++){
        int xx=xb*8+bit;
        if(xx<w&&(b&(1<<bit))){
          int dx=flipX?(x+(w-1-xx)):(x+xx);
          spr.drawPixel(dx,y+yy,color);
        }
      }
    }
  }
}

static void drawAlert(const String& line1,const String& line2,uint32_t bg,uint32_t fg){
  spr.fillCircle(120,120,85,bg);
  spr.setTextDatum(textdatum_t::middle_center);
  spr.setTextColor(fg); spr.setTextSize(2);
  spr.drawString(line1,120,100);
  spr.drawString(line2,120,138);
}

static void renderCorollaScene(const CarData& d){
  spr.fillScreen(TFT_BLACK);
  const int horizonY=160;
  drawPerspectiveGrid(horizonY);
  float mph=uSpeed(d.speed_kph);   // in the display unit
  spr.setTextDatum(textdatum_t::middle_center); spr.setTextSize(4); spr.setTextColor(C(255,255,255));
  spr.drawString(String((int)roundf(mph)),120,60);
  int carX=(240-COROLLA_W)/2, carY=horizonY-COROLLA_H+2;
  draw1BPPBitmap(carX,carY,corolla_bits,COROLLA_W,COROLLA_H,C(255,255,255),true);
}

static void renderRPM(const CarData& d){
  spr.fillScreen(C(5,2,15));cornerDeco();
  segArc(d.rpm,0,7000,36,0.57f,0.85f,C(220,0,0),C(230,180,0),C(255,0,180),C(25,15,35));
  spr.fillArc(120,120,115,108,135.0f+0.85f*270.0f,135.0f+270.0f,C(0,255,0));
  spr.drawCircle(120,120,87,C(220,40,0));
  drawDialLabels(120,120,74,0,7,7,"k",C(255,255,255));
  glowText(String((int)d.rpm),120,100,3,C(230,40,0),C(70,10,0));
  glowText("RPM",120,130,1,C(200,40,0),C(60,0,0));
  if(TRANSMISSION_MANUAL){ String gs=d.gear>0?"GEAR "+String(d.gear):"GEAR N";
    glowText(gs,120,155,2,C(255,140,0),C(80,30,0)); }
  spr.setTextDatum(textdatum_t::middle_center);spr.setTextSize(1);spr.setTextColor(C(100,60,60));
  spr.drawString("LOAD",120,178);
  spr.fillRoundRect(80,184,80,6,3,C(20,20,35));
  spr.fillRoundRect(80,184,(int)(d.load_pct/100.0f*80),6,3,C(220,40,0));
  modeDots(0,4);
}
static void renderLoad(const CarData& d){
  spr.fillScreen(C(5,2,15));cornerDeco();
  segArc(d.load_pct,0,100,30,0.6f,0.85f,C(220,0,0),C(230,180,0),C(255,0,180),C(25,15,35));
  spr.drawCircle(120,120,87,C(255,140,0));
  glowText(String((int)d.load_pct)+"%",120,100,3,C(255,140,0),C(80,30,0));
  glowText("ENGINE LOAD",120,135,1,C(200,100,0),C(50,20,0));
  modeDots(2,4);
}
static void renderMPG(const CarData& d){
  spr.fillScreen(C(5,2,15)); cornerDeco();
  float mph=d.speed_kph*0.621371f;
  float mpg=(mph>1.0f&&d.maf_g_s>0.1f)
            ?constrain(d.speed_kph*7.103f/d.maf_g_s,0.0f,99.9f):0.0f;
  segArc(mpg,0,100,30,0.25f,0.6f,C(220,0,0),C(230,180,0),C(255,255,255),C(25,15,35));
  spr.drawCircle(120,120,87,C(180,180,180));
  if(!UNITS_METRIC) drawDialLabels(120,120,74,0,100,4,"",C(255,255,255));   // mpg dial numbers
  if(mph<1.0f||d.maf_g_s<0.1f)
    glowText("--",120,100,3,C(80,80,80),C(20,20,20));
  else
    glowText(UNITS_METRIC?fmtF(uEcon(mpg),1):String((int)mpg),120,100,3,C(255,255,255),C(60,60,60));
  glowText(UNITS_METRIC?"L/100KM":"MPG",120,130,1,C(255,255,255),C(60,60,60));
  modeDots(1,4);
}
static void renderSystems(const CarData& d){
  spr.fillScreen(C(5,2,15));cornerDeco();
  uint32_t tc=d.coolant_c<95?C(220,0,0):d.coolant_c<105?C(230,180,0):C(255,0,180);
  segArc(d.coolant_c,40,120,28,0.69f,0.81f,C(220,0,0),C(230,180,0),C(255,0,180),C(25,15,35));
  spr.drawCircle(120,120,87,tc);
  drawDialLabels(120,120,74,(int)uTemp(40),(int)uTemp(120),4,"",C(255,255,255));
  glowText(String((int)roundf(uTemp(d.coolant_c))),108,110,3,tc,C(30,30,0));
  spr.drawCircle(140,97,4,tc);glowText(U_TEMP,154,110,3,tc,C(30,30,0));
  glowText("ENGINE TEMP",120,143,1,C(150,100,0),C(30,20,0));
  spr.setTextSize(1);spr.setTextDatum(textdatum_t::middle_center);spr.setTextColor(C(80,60,80));
  char iatbuf[16];snprintf(iatbuf,sizeof(iatbuf),"IAT %.0f%s",uTemp(d.iat_c),U_TEMP);
  spr.drawString(iatbuf,120,195);
  modeDots(0,4);
}
static void renderFuelTrim(const CarData& d){
  spr.fillScreen(C(5,2,15)); cornerDeco();
  // Long term trim as main arc (-25% to +25%)
  float ltft_c=constrain(d.ltft,-25.0f,25.0f);
  segArc(ltft_c+25.0f,0,50,30,0.35f,0.55f,C(0,200,80),C(230,180,0),C(220,0,0),C(25,15,35));
  uint32_t lc=fabsf(d.ltft)<5?C(255,255,255):fabsf(d.ltft)<12?C(230,180,0):C(220,0,0);
  uint32_t sc=fabsf(d.stft)<5?C(255,255,255):fabsf(d.stft)<12?C(230,180,0):C(220,0,0);
  spr.drawCircle(120,120,87,lc);
  glowText("LONG TERM",120,75,1,C(140,100,0),C(35,25,0));
  char lb[12];snprintf(lb,sizeof(lb),"%+.1f%%",d.ltft);
  glowText(String(lb),120,97,2,lc,C(20,20,20));
  spr.drawFastHLine(60,118,120,C(40,30,40));
  glowText("SHORT TERM",120,140,1,C(140,100,0),C(35,25,0));
  char sb[12];snprintf(sb,sizeof(sb),"%+.1f%%",d.stft);
  glowText(String(sb),120,162,2,sc,C(20,20,20));
  glowText("FUEL TRIM",120,200,1,C(180,100,0),C(50,25,0));
  modeDots(2,4);
}
static void renderThrottle(const CarData& d){
  spr.fillScreen(C(5,2,15)); cornerDeco();
  float eff=constrain(d.throttle,0.0f,100.0f);
  segArc(eff,0,100,30,0.5f,0.8f,C(0,180,220),C(230,180,0),C(220,0,0),C(25,15,35));
  spr.drawCircle(120,120,87,C(0,160,200));
  drawDialLabels(120,120,74,0,100,5,"",C(255,255,255));
  glowText(String((int)eff)+"%",120,100,3,C(255,255,255),C(60,60,60));
  glowText("THROTTLE",120,135,1,C(255,255,255),C(60,60,60));
  modeDots(1,4);
}

static void renderAvgMPG(const CarData& d){
  spr.fillScreen(C(5,2,15)); cornerDeco();
  float display=constrain(d.avgMPG,0.0f,50.0f);
  segArc(display,0,50,30,0.25f,0.6f,C(220,0,0),C(230,180,0),C(255,255,255),C(25,15,35));
  spr.drawCircle(120,120,87,C(180,180,180));
  if(!UNITS_METRIC) drawDialLabels(120,120,74,0,50,5,"",C(255,255,255));
  if(d.avgMPG<=0)
    glowText("--",120,95,3,C(80,80,80),C(20,20,20));
  else
    glowText(UNITS_METRIC?fmtF(uEcon(d.avgMPG),1):String((int)d.avgMPG),120,95,3,C(255,255,255),C(60,60,60));
  glowText(UNITS_METRIC?"AVG L/100KM":"AVG MPG",120,130,1,C(255,255,255),C(60,60,60));
  spr.setTextSize(1); spr.setTextDatum(textdatum_t::middle_center);
  spr.setTextColor(C(160,160,160));
  char buf[24];
  snprintf(buf,sizeof(buf),"over %d mi",(int)d.avgDist_mi);
  spr.drawString(buf,120,155);
  spr.setTextColor(C(60,40,40));
  spr.drawString("hold btn 3s to reset",120,175);
  modeDots(1,4);
}

static void renderTiming(const CarData& d){
  spr.fillScreen(C(5,2,15)); cornerDeco();
  float t=constrain(d.timing,-10.0f,35.0f);
  segArc(t+10.0f,0,45,30,0.2f,0.55f,C(220,60,0),C(230,180,0),C(0,200,80),C(25,15,35));
  uint32_t tc=d.timing>15?C(255,255,255):d.timing>5?C(230,180,0):C(220,60,0);
  spr.drawCircle(120,120,87,tc);
  drawDialLabels(120,120,74,-10,35,5,"",C(255,255,255));
  char tb[10];snprintf(tb,sizeof(tb),"%.1f",d.timing);
  glowText(String(tb),108,112,3,tc,C(30,20,0));
  spr.drawCircle(140,95,3,tc);
  glowText("TIMING ADV",120,147,1,C(200,140,0),C(50,30,0));
  modeDots(3,4);
}

static void renderShiftPattern(const CarData& d){
  static float kx=120,ky=120;
  // Gear knob target positions (1-5)
  static const float gx[]={75,75,120,120,168};
  static const float gy[]={78,162,78,162,78};
  float tx=120,ty=120;
  if(d.gear>=1&&d.gear<=5){tx=gx[d.gear-1];ty=gy[d.gear-1];}
  if(spr.firstBand()){ kx+=(tx-kx)*0.35f; ky+=(ty-ky)*0.35f; }

  spr.fillScreen(C(5,2,15)); cornerDeco();
  uint32_t rail=C(70,35,10);
  // Horizontal gate
  spr.drawFastHLine(58,120,124,rail);
  // Column verticals
  spr.drawFastVLine(75,78,84,rail);
  spr.drawFastVLine(120,78,84,rail);
  spr.drawFastVLine(168,78,42,rail); // right col only top half (no 6th gear)

  // Gear position indicators
  for(int g=0;g<5;g++){
    bool active=(d.gear==g+1);
    uint32_t bg=active?C(100,20,0):C(15,8,5);
    uint32_t border=active?C(255,80,0):C(50,25,10);
    spr.fillCircle((int)gx[g],(int)gy[g],14,bg);
    spr.drawCircle((int)gx[g],(int)gy[g],14,border);
    if(active){spr.drawCircle((int)gx[g],(int)gy[g],15,C(200,60,0));}
    spr.setTextDatum(textdatum_t::middle_center);spr.setTextSize(2);
    spr.setTextColor(active?C(255,255,255):C(60,30,10));
    spr.drawString(String(g+1),(int)gx[g],(int)gy[g]);
  }
  // Neutral label on gate
  spr.setTextSize(1);spr.setTextDatum(textdatum_t::middle_center);spr.setTextColor(C(60,35,10));
  spr.drawString("N",120,108);

  // Animated shift knob
  spr.fillCircle((int)kx,(int)ky,9,C(180,90,20));
  spr.drawCircle((int)kx,(int)ky,9,C(255,200,80));
  spr.drawCircle((int)kx,(int)ky,10,C(120,60,10));

  // Info at bottom
  String gs=d.gear>0?"GEAR "+String(d.gear):"NEUTRAL";
  glowText(gs,120,198,2,C(255,140,0),C(70,35,0));
  float mph=uSpeed(d.speed_kph);
  spr.setTextSize(1);spr.setTextDatum(textdatum_t::middle_center);spr.setTextColor(C(80,50,30));
  char sb[28];snprintf(sb,sizeof(sb),"%d %s  %d rpm",(int)mph,U_SPEED,(int)d.rpm);
  spr.drawString(sb,120,215);
  modeDots(2,4);
}

static void renderFuelUsed(const CarData& d){
  spr.fillScreen(C(5,2,15)); cornerDeco();
  // Instantaneous fuel rate: gal/hr from MAF
  static constexpr float GAL_PER_G_AIR = 1.0f/(14.7f*745.0f*3.78541f);
  float trim=constrain(1.0f+(d.ltft+d.stft)/100.0f,0.5f,2.0f);
  float rate=d.maf_g_s*trim*3600.0f*GAL_PER_G_AIR;
  spr.drawCircle(120,120,87,C(0,160,200));
  // Gallons used (large centre)
  char gb[12];
  if(d.fuel_gal<10.0f) snprintf(gb,sizeof(gb),"%.3f",d.fuel_gal);
  else                 snprintf(gb,sizeof(gb),"%.2f",d.fuel_gal);
  glowText(String(gb),120,90,3,C(255,255,255),C(40,40,40));
  glowText("GAL USED",120,125,1,C(255,255,255),C(40,40,40));
  spr.drawFastHLine(55,143,130,C(25,30,40));
  // Current burn rate
  char rb[16];snprintf(rb,sizeof(rb),"%.3f gal/hr",rate);
  glowText(String(rb),120,163,1,C(255,255,255),C(40,40,40));
  glowText("CURRENT RATE",120,180,1,C(255,255,255),C(40,40,40));
  spr.setTextSize(1);spr.setTextDatum(textdatum_t::middle_center);
  spr.setTextColor(C(60,40,40));
  spr.drawString("hold btn 3s to reset",120,208);
  modeDots(3,4);
}

static void renderOdometer(const CarData& d){
  spr.fillScreen(C(5,2,15)); cornerDeco();
  spr.drawCircle(120,120,87,C(0,180,100));
  // Total tracked miles (committed miles + sub-0.1 accumulator)
  char ob[16];
  snprintf(ob, sizeof(ob), "%ld", (long)uDist(d.odo_mi));
  glowText(String(ob),120,82,3,C(255,255,255),C(40,40,40));
  glowText(UNITS_METRIC?"KM TRACKED":"MILES TRACKED",120,115,1,C(255,255,255),C(40,40,40));
  spr.drawFastHLine(50,133,140,C(20,40,28));
  // Trip miles
  char tb[14];
  float tr=uDist(d.trip_mi);
  if(tr<100.0f) snprintf(tb,sizeof(tb),"%.2f%s",tr,U_DIST);
  else          snprintf(tb,sizeof(tb),"%.1f%s",tr,U_DIST);
  glowText(String(tb),120,155,2,C(255,255,255),C(40,40,40));
  glowText("THIS TRIP",120,175,1,C(255,255,255),C(40,40,40));
  spr.setTextSize(1);spr.setTextDatum(textdatum_t::middle_center);spr.setTextColor(C(60,60,60));
  spr.drawString("trip resets on power cycle",120,207);
  modeDots(3,4);
}




// ── Generic retro renderers for the newer screens ────────────────────
namespace retro {
  static uint32_t toneC(Tone t){
    switch(t){ case T_DIM: return C(110,70,90); case T_GOOD: return C(0,220,90); case T_WARN: return C(230,180,0);
               case T_BAD: return C(255,40,40); case T_ACCENT: return C(255,0,180); default: return C(255,255,255); }
  }
  static void gauge(const GaugeSpec& g){
    spr.fillScreen(C(5,2,15)); cornerDeco();
    const int ns=30; float pct=g.pct();
    float lo=g.centerZero?min(pct,0.5f):0, hi=g.centerZero?max(pct,0.5f):pct;
    for(int i=0;i<ns;i++){
      float a0=135.0f+(float)i/ns*270.0f+1.2f, a1=135.0f+(float)(i+1)/ns*270.0f-1.2f;
      float sp=(i+0.5f)/ns; bool lit=sp>=lo&&sp<=hi;
      uint32_t cl;
      if(g.lowZones) cl=sp<g.dangerFrac?C(220,0,0):sp<g.warnFrac?C(230,180,0):C(0,200,220);
      else           cl=sp>=g.dangerFrac?C(255,0,180):sp>=g.warnFrac?C(230,180,0):C(220,0,0);
      if(g.solid) cl=g.solid;
      spr.fillArc(120,120,110,90,a0,a1,lit?cl:C(25,15,35));
    }
    spr.drawCircle(120,120,87,C(220,40,0));
    spr.setTextDatum(textdatum_t::middle_center); spr.setTextSize(1); spr.setTextColor(C(255,255,255));
    for(int i=0;i<=g.ticks;i++){
      float t=(float)i/g.ticks, rad=(135+270*t)*DEG_TO_RAD; char b[8];
      snprintf(b,sizeof(b),"%d",(int)roundf((g.mn+(g.mx-g.mn)*t)/g.tickDiv));
      spr.drawString(g.labels?g.labels[i]:b,120+(int)(cosf(rad)*74),120+(int)(sinf(rad)*74));
    }
    String h=g.valid?g.hero:String("--");
    int sz=h.length()>6?2:3;
    glowText(h,120,100,sz,g.valid?(g.heroTone==T_NORM?C(230,40,0):toneC(g.heroTone)):C(80,80,80),C(60,10,0));
    if(g.heroDegree&&g.valid) spr.drawCircle(120+h.length()*9*sz/3+6,91,3,C(230,40,0));
    glowText(g.title,120,130,1,C(200,100,0),C(50,20,0));
    if(g.sub.length()) glowText(g.sub,120,155,g.sub.length()>12?1:2,g.subTone==T_NORM?C(255,140,0):toneC(g.subTone),C(70,30,0));
    if(g.hint){ spr.setTextSize(1); spr.setTextColor(C(90,50,60)); spr.drawString(g.hint,120,182); }
    modeDots();
  }
  static void info(const InfoSpec& s){
    spr.fillScreen(C(5,2,15)); cornerDeco();
    spr.drawCircle(120,120,112,C(80,0,60));
    bool hasHero=s.hero.length()>0;
    glowText(s.title,120,hasHero?46:58,1,C(255,0,180),C(70,0,50));
    if(hasHero){
      int sz=s.hero.length()>7?2:3;
      glowText(s.hero,120,78,sz,s.heroTone==T_NORM?C(230,40,0):toneC(s.heroTone),C(60,10,0));
      if(s.unit&&s.unit[0]){ spr.setTextSize(1); spr.setTextColor(C(200,100,0)); spr.drawString(s.unit,120,101); }
    }
    int top; for(int i=0;i<s.n;i++){
      int y=infoRowY(s,i,top), w=min(80,chordHalf(y,20));
      spr.setTextSize(1);
      spr.setTextDatum(textdatum_t::middle_left);  spr.setTextColor(C(200,100,0)); spr.drawString(s.rows[i].label,120-w,y);
      spr.setTextDatum(textdatum_t::middle_right); spr.setTextColor(toneC(s.rows[i].tone)); spr.drawString(s.rows[i].value,120+w,y);
      if(i<s.n-1) spr.drawFastHLine(120-w,y+9,2*w,C(40,12,40));
    }
    spr.setTextDatum(textdatum_t::middle_center);
    int last=s.n?infoRowY(s,s.n-1,top):120;
    if(s.hint&&last<196){ spr.setTextSize(1); spr.setTextColor(C(90,50,60)); spr.drawString(s.hint,120,207); }
    modeDots();
  }
  static void toast(const char* title,const String& detail,float level){
    spr.fillRoundRect(25,90,190,60,10,C(20,0,40)); spr.drawRoundRect(25,90,190,60,10,C(255,0,180));
    glowText(title,120,108,strlen(title)>11?1:2,C(255,0,180),C(70,0,50));
    if(level>=0){
      int n=12, lit=(int)roundf(clamp01(level)*n);
      for(int i=0;i<n;i++) spr.fillRect(48+i*12,128,9,10,i<lit?C(255,140,0):C(40,15,40));
    } else if(detail.length()) glowText(detail,120,132,1,C(255,140,0),C(60,20,0));
  }
  static void alert(const char* l1,const String& l2){ drawAlert(l1,l2,C(220,0,0),C(255,255,255)); }
  static void chip(const char* text){
    spr.setTextSize(1); int w=strlen(text)*6+14;
    spr.fillRoundRect(120-w/2,33,w,14,7,C(30,0,30)); spr.drawRoundRect(120-w/2,33,w,14,7,C(255,0,180));
    spr.setTextDatum(textdatum_t::middle_center); spr.setTextColor(C(255,0,180)); spr.drawString(text,120,40);
  }
  static void speed(const CarData& d){ renderCorollaScene(d); }
  static void shift(const CarData& d){ renderShiftPattern(d); }
  static void odometer(const CarData& d){ renderOdometer(d); }
  static const StyleOps OPS={"RETROWAVE",gauge,info,speed,shift,odometer,toast,alert,chip,C(255,0,180)};
}

// The original hand-built retro screens
static bool retroLegacy(ScreenId id,const CarData& d){
  switch(id){
    case S_RPM:      renderRPM(d);      return true;
    case S_MPG:      renderMPG(d);      return true;
    case S_LOAD:     renderLoad(d);     return true;
    case S_TIMING:   renderTiming(d);   return true;
    case S_THROTTLE: renderThrottle(d); return true;
    case S_COOLANT:  renderSystems(d);  return true;
    case S_AVGMPG:   renderAvgMPG(d);   return true;
    case S_FUELTRIM: renderFuelTrim(d); return true;
    case S_FUELUSED: renderFuelUsed(d); return true;
    default: return false;
  }
}
