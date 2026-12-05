/* Blueberry OS - boot screen */
#include "config.h"
#include "gfx.h"
#include "text.h"
#include "ui.h"
#include "anim.h"
#include "kstring.h"
#include "pointer.h"
#include "usb.h"
#include "timer.h"

/* ================================================================== BOOT SCREEN
   script.js: black, "BluBerry OS 1" (10u, 600, -.03em) + a small outlined pill "previously SlurpOs" (3.6u, raised .9em),
   7u below it a 34u x 3px progress bar that fills linearly. Flex column, centred both ways. */
static u32 *BASEL,*BFL;            /* phone-sized copies: boot screen without the bar / boot screen at 100% */
static float BAR_X,BAR_Y,BAR_W,BAR_H;
static void bar_draw(float frac){
  PLOT=plot_bb;
  int y0=ifloor(BAR_Y)-2,y1=(int)(BAR_Y+BAR_H)+3,x0=ifloor(BAR_X)-2,x1=(int)(BAR_X+BAR_W)+3;
  for(int y=y0;y<y1;y++)memcpy(&bb[y*SW+x0],&BASEL[(y-SY)*sw+(x0-SX)],(x1-x0)*4);
  float fx=BAR_X+BAR_W*frac, cx=BAR_X+BAR_W/2,cy=BAR_Y+BAR_H/2;
  for(int y=y0;y<y1;y++)for(int x=x0;x<x1;x++){
    int c=cov(sd_rr(x+.5f,y+.5f,cx,cy,BAR_W/2,BAR_H/2,BAR_H/2)); if(!c)continue;
    plot_bb(x,y,0xffffff,c*46/255);                                   /* track: rgba(255,255,255,.18) */
    int f=(int)(clampf(fx-(x+.5f)+.5f,0,1)*255); if(f)plot_bb(x,y,0xffffff,c*f/255); }   /* fill: scaleX(frac), clipped by the track's rounded corners */
}
void boot_draw(void){
  PLOT=plot_bb; for(int i=0;i<SW*SH;i++)bb[i]=0x26262b;                      /* backdrop around the device */
  for(int y=0;y<sh;y++)for(int x=0;x<sw;x++)bb[(SY+y)*SW+SX+x]=0;            /* the device screen: black */
  float fs=10.f*U, ls=-.03f*fs;
  const char*T1="BluBerry OS 1";
  float TW=tw(0,fs,T1,ls), x0=SX+(sw-TW)/2;
  float TH=1.211f*fs+7.f*U+3.f*PS, top=SY+(sh-TH)/2, base=top+.969f*fs;
  txt(0,fs,x0,base,T1,0xffffff,255,ls);
  BAR_W=34.f*U;BAR_H=3.f*PS;BAR_X=SX+(sw-BAR_W)/2;BAR_Y=top+1.211f*fs+7.f*U;
  for(int y=0;y<sh;y++)memcpy(&BASEL[y*sw],&bb[(SY+y)*SW+SX],sw*4);
  bar_draw(0);
}
void boot_screen_init(void){BASEL=alloc(sw*sh*4); BFL=alloc(sw*sh*4);}
void boot_progress(u32 t0){
  /* ---- the progress bar */
  int lastpx=-1; float bartot=BAR_W*4.f;
  for(;;){ u32 e=now_ms()-t0; if(e>=BOOT_MS)break; float f=(float)e/BOOT_MS; int px=(int)(f*bartot);
    if(px!=lastpx){lastpx=px; bar_draw(f); blit(ifloor(BAR_X)-2,ifloor(BAR_Y)-2,(int)BAR_W+6,(int)BAR_H+6);}
    mouse_poll(); usb_poll(); evd=evu=0; }
  bar_draw(1.f); blit(ifloor(BAR_X)-2,ifloor(BAR_Y)-2,(int)BAR_W+6,(int)BAR_H+6);
}
void boot_fade_out(void){
  /* ---- the boot screen fades out over the lock screen (endBoot: opacity .4s ease) */
  for(int y=0;y<sh;y++)memcpy(&BFL[y*sw],&bb[(SY+y)*SW+SX],sw*4);
  scene_draw(); for(int y=0;y<sh;y++)memcpy(&BASEL[y*sw],&bb[(SY+y)*SW+SX],sw*4);   /* BASEL now holds the lock screen */
  u32 f0=now_ms();
  for(;;){ u32 e=now_ms()-f0; if(e>=BOOT_FADE_MS)break; int o=(int)((1.f-bez((float)e/BOOT_FADE_MS))*256.f);   /* o: how much of the boot screen is left */
    for(int y=0;y<sh;y++){u32*s=&BASEL[y*sw],*b=&BFL[y*sw],*d=&bb[(SY+y)*SW+SX];
      for(int x=0;x<sw;x++){u32 c=s[x],k=b[x];
        d[x]=((((c>>16&255)*(256-o)+(k>>16&255)*o)>>8)<<16)|((((c>>8&255)*(256-o)+(k>>8&255)*o)>>8)<<8)|(((c&255)*(256-o)+(k&255)*o)>>8);}}
    present(); mouse_poll(); usb_poll(); evd=evu=0; }
}
