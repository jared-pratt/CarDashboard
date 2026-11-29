import sys
src,dst=sys.argv[1],sys.argv[2]
m=open(src).read()
a=m.index('template<uint8_t CS_PIN>'); b=m.index('static Canvas spr(&disp1);')
m=m[:a]+'static LGFX_Sprite disp1, disp2, disp3;\nstatic lgfx::LovyanGFX* const DISPS[3]={&disp1,&disp2,&disp3};\n'+m[b:]
a=m.index('static void initPanels(){'); b=m.index('\n}\n',a)+3
m=m[:a]+'static void initPanels(){ for(auto* d:{&disp1,&disp2,&disp3}){ d->setColorDepth(16); d->createSprite(240,240); d->fillScreen(0);} }\n'+m[b:]
open(dst,'w').write(m)
