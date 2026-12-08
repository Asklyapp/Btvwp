/* Blueberry OS - shell
   the main loop: pointer / touch gestures, locking, frame pacing */
#include "config.h"
#include "gfx.h"
#include "ui.h"
#include "assets.h"
#include "pointer.h"
#include "timer.h"
#include "rtc.h"
#include "appfw.h"

  /* ---- phone: lock screen, swipe up to unlock */
void shell_run(void){
  evd=evu=0; dirty=1;
  int drag=0; float gy=0,gpy=0,gvy=0,gdy=0; u32 gpt=0;
  int tdrag=0; int tapI=-1,adrag=0; float tapx=0,tapy=0,agx=0,agy=0,adx=0,ady=0;   /* tapI: the icon under a finger that is down (script.js tapS). adrag: a finger on the bottom strip of an open app (script.js g) */
  u32 n0=now_ms(),last=now_us(),lastrtc=n0,idle0=n0,lastclk=n0; int lastmin=T.m;
  u32 fint=8333,fcnt=0,a_t0=0; int inanim=0; float cost=0.f;   /* frame interval in us: 120 Hz, drops to 60 Hz when a frame costs too much */
  float zone=ZONE_CSS_PX*PS;
  for(;;){
    int got=input_poll();
    u32 n=now_ms(),nu=now_us(); NOW=nu;
    if(got){
      int down=evd,up=evu; evd=evu=0; idle0=n;
      if(locked){
        if(down&&!drag&&mx>=SX&&mx<SX+sw&&my>=SY+sh-(int)zone&&my<SY+sh){drag=1;gy=gpy=(float)my;gpt=nu;gvy=0;gdy=0;Lmoving=0;}   /* pointerdown on the bottom zone */
        if(drag){float dt=(float)(nu-gpt)*.001f; if(dt<1)dt=1; gvy=.6f*((gpy-my)/dt)+.4f*gvy; gpy=(float)my; gpt=nu; gdy=gy-my; Ly=gdy>0?-gdy:0; dirty=1;}   /* pointermove */
        if(up&&drag){drag=0;                                                                                                             /* pointerup */
          if(gdy>sh*.16f||gvy>.5f*PS)unlock_now(gvy,n,nu,&idle0);
          else{Lt=0;Lv=-gvy*1000.f;Lmoving=1;}
          dirty=1;}
      }
      if(!locked&&!app_state){   /* page swiping (script.js: pager pointerdown / pointermove / endPage) */
        if(down&&!pd&&mx>=SX&&mx<SX+sw&&my>=SY+(int)(44.f*PS)&&my<SY+sh-(int)zone){pd=1;pdr=0;pdx0=pdlx=(float)mx;pdsx=Ps;pdlt=nu;pdv=0;Pmov=0;}
        if(pd){float dx=(float)mx-pdx0; if(fabs_(dx)>6.f*PS)pdr=1;
          if(pdr){float dt=(float)(nu-pdlt)*.001f; if(dt<1)dt=1; pdv=.6f*(((float)mx-pdlx)/dt*1000.f)+.4f*pdv; pdlx=(float)mx; pdlt=nu; Ps=band(pdsx+dx); dirty=1;}}
        if(up&&pd){pd=0; float v=pdr?pdv:0.f; int nn=clampi(ifloor(-(Ps+v*.15f)/sw+.5f),0,pages-1); Pt=-(float)nn*sw; Pv=v; Pmov=1; dirty=1;}
      }
      if(!locked){
        if(!app_state){   /* tapDown / pointerup: an icon opens the instant the finger lifts (a page swipe or a move of more than 10 px is not a tap) */
          if(down&&!entering){int hi=home_hit(mx-SX,my-SY); if(hi>=0){tapI=hi;tapx=(float)mx;tapy=(float)my;}}
          if(tapI>=0&&(pdr||(mx-tapx)*(mx-tapx)+(my-tapy)*(my-tapy)>100.f*PS*PS))tapI=-1;
          if(up&&tapI>=0){int id=tapI; tapI=-1; app_launch(id); dirty=1;}
          if(up)tapI=-1;
        }else{   /* an app is open: swipe up from the bottom strip (script.js zone pointerdown / pointermove / pointerup) */
          if(down&&!adrag&&mx>=SX&&mx<SX+sw&&my>=SY+sh-(int)zone&&my<SY+sh){adrag=1;agx=(float)mx;agy=gpy=(float)my;gpt=nu;gvy=0;adx=ady=0;app_drag_begin();}
          if(adrag){float dt=(float)(nu-gpt)*.001f; if(dt<1)dt=1; gvy=.6f*((gpy-my)/dt)+.4f*gvy; gpy=(float)my; gpt=nu; adx=mx-agx; ady=agy-my;
            if(ady>0)app_drag(adx,ady,nu/1000); dirty=1;}
          if(up&&adrag){adrag=0; app_release(ady,gvy,nu/1000); dirty=1;}
          /* a finger inside the app (not the bottom strip): the app gets down / move / up in its own pixels */
          if(down&&!adrag&&mx>=SX&&mx<SX+sw&&my>=SY&&my<SY+sh-(int)zone){int r=app_touch(APP_TOUCH_DOWN,(float)(mx-SX),(float)(my-SY)); if(r>=0){tdrag=1; if(r>0)dirty=1;}}
          else if(tdrag&&up){tdrag=0; if(app_touch(APP_TOUCH_UP,(float)(mx-SX),(float)(my-SY))>0)dirty=1;}
          else if(tdrag&&mb){if(app_touch(APP_TOUCH_MOVE,(float)(mx-SX),(float)(my-SY))>0)dirty=1;}
        }
      }
      if(!dirty)cursor_move();
    }
    if(!locked&&n-lastclk>=125&&!(Lmoving||Pmov||entering||pd||drag||app_active())){lastclk=n; clock_icon_update(n); cdirty=1;}               /* the clock icon's hands */
    if(AUTO_LOCK_MS&&!locked&&n-idle0>=AUTO_LOCK_MS)lock_now();
    if(n-lastrtc>=500){lastrtc=n; rtc(&T); if(T.m!=lastmin){lastmin=T.m; lock_build(); clock_build(); dirty=1;}}
    /* ---- frame pacing: nothing moving -> idle; otherwise draw at most once per fint (120 Hz, or 60 Hz if the machine can not keep up) */
    if(!(Lmoving||Pmov||entering||dirty||cdirty||app_busy())){ last=nu-fint; cpu_relax(); inanim=0; continue; }
    if((u32)(nu-last)<fint){ cpu_relax(); continue; }
    float dt=(float)(nu-last)*1e-6f; last=nu; if(dt>.05f)dt=.05f; int anim=Lmoving||Pmov||entering||pd||drag||adrag||app_busy();                         /* real elapsed time: animations stay on schedule even if a frame is slow */
    if(Lmoving){ if(!spring_step(dt)){Lmoving=0; if(Ldone==1)lockingDown=0; else if(Ldone==2){lockvis=0;unlocking=0;} Ldone=0;} dirty=1; }
    if(Pmov){ if(!pspring(dt))Pmov=0; dirty=1; }
    if(app_busy()){ app_step(dt); dirty=1; }                                                           /* app windows: the springs of script.js loop() */
    if(entering){ dirty=1; if((u32)(nu-ent_t0)>=840000u)entering=0; }                    /* ENTER: the dock is the last to arrive (.13 + .7 s) */
    if(dirty){dirty=0;cdirty=0; scene_draw(); present();}
    else if(cdirty){cdirty=0; scene_draw(); const Ico*c=&IC[ICON_CLOCK]; present_rect(c->gx+(ICON_CLOCK/PER)*sw+home_ox()-2,c->gy-2,IW+4,IW+4);}
    if(anim){u32 c=now_us()-nu; cost=cost*.8f+(float)c*.2f; cost_us=(u32)cost;      /* fps readout counts only frames of a real animation */
     if(cost>7500.f)fint=16667; else if(cost<5500.f)fint=8333;
     if(!inanim){inanim=1;fcnt=0;a_t0=nu;} fcnt++;
     if((u32)(nu-a_t0)>=300000u){fps_v=fcnt*1000000u/(nu-a_t0);a_t0=nu;fcnt=0;}}
    else inanim=0;
  }
}
