/* Blueberry OS - status bar */
#include "gfx.h"
#include "text.h"
#include "ui.h"
#include "rtc.h"
#include "util.h"
#include "kstring.h"

static int st_dark; static u32 fgc(void){return st_dark?0x000000:0xffffff;}   /* status colour: white on the home / lock screen, black over a light app */
Layer STI,STT;                       /* status icons / status clock (the clock is hidden while locked) */
static int in_wifi(float x,float y){float dx=x-8.5f,dy=y-11.8f; if(dy>=0||fabs_(dx)>-dy)return 0; float r=sqrtf_(dx*dx+dy*dy);
  return (r>=8.6f&&r<=11.5f)||(r>=4.8f&&r<=7.4f)||r<=3.f;}
static int in_cap(float x,float y){if(x<25.f)return 0;float a=(x-25.f)/1.5f,b=(y-6.5f)/2.2f;return a*a+b*b<=1.f;}
void status_build(void){
  float cy=7.575f*U, right=sw-7.6f*U;
  target_layer(&STI); memset(STI.px,0,STI.w*STI.h*4);
  /* battery 27x13 */
  float bwid=6.9f*U, bs=bwid/27.f, bx=right-bwid, by=cy-6.5f*bs;
  for(int y=ifloor(by)-2;y<(int)(by+13*bs)+3;y++)for(int x=ifloor(bx)-2;x<(int)(bx+27*bs)+3;x++){   /* outline, stroke 1, opacity .4 */
    int c=cov(fabs_(sd_rr(x+.5f,y+.5f,bx+12*bs,by+6.5f*bs,11.5f*bs,6.f*bs,3.8f*bs))-.5f*bs); if(c)PLOT(x,y,fgc(),c*102/255);}
  sshape(in_cap,bx,by,bs,27,13,fgc(),115);                                                      /* terminal, opacity .45 */
  rr(bx+2*bs,by+2*bs,20*bs,9*bs,2.4f*bs,fgc(),255);                                             /* level */
  {float f=8.4f*bs; float w=tw(1,f,"100",0); txt(1,f,bx+12*bs-w*.5f,by+9.7f*bs,"100",st_dark?0xffffff:0x000000,255,0);}
  /* wifi 17x12 */
  float wd=4.35f*U, ws=wd/17.f, wx=bx-1.5f*U-wd; sshape(in_wifi,wx,cy-6*ws,ws,17,12,fgc(),255);
  /* signal 18x12 */
  float sd=4.6f*U, ss=sd/18.f, sx=wx-1.5f*U-sd, sy=cy-6*ss;
  rr(sx,sy+7.6f*ss,3*ss,4.4f*ss,1*ss,fgc(),255); rr(sx+4.8f*ss,sy+5.1f*ss,3*ss,6.9f*ss,1*ss,fgc(),255);
  rr(sx+9.6f*ss,sy+2.5f*ss,3*ss,9.5f*ss,1*ss,fgc(),255); rr(sx+14.4f*ss,sy,3*ss,12*ss,1*ss,fgc(),255);
  layer_bounds(&STI);
}
void clock_build(void){   /* .time: 4.23u, 600, left padding 12.6u */
  target_layer(&STT); memset(STT.px,0,STT.w*STT.h*4);
  char tb[16],*p; int h12=T.h%12; if(!h12)h12=12; p=itoa2(tb,h12,1); *p++=':'; itoa2(p,T.m,2);
  float fs=4.23f*U; txt(0,fs,12.6f*U,7.575f*U+.3635f*fs,tb,fgc(),255,-.2f*PS);
  layer_bounds(&STT);
}
void status_set_dark(int d){st_dark=d; status_build(); clock_build();}
