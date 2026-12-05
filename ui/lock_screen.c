/* Blueberry OS - lock screen */
#include "gfx.h"
#include "text.h"
#include "ui.h"
#include "rtc.h"
#include "util.h"
#include "kstring.h"

/* ================================================================== LOCK SCREEN + STATUS BAR (index.html + style.css) */
Layer LOCK;                          /* lock screen content */
/* icons, copied from the SVGs in index.html */
static const float FL1[]={8,2,16,2,15,8,9,8}, FL2[]={9,9,15,9,15,11,14,13,14,22,10,22,10,13,9,11}, CAMB[]={9,3,15,3,16.5f,5,7.5f,5};
static int in_flash(float x,float y){return pip(FL1,4,x,y)||pip(FL2,8,x,y);}
static int in_cam(float x,float y){float dx=x-12,dy=y-13; if(dx*dx+dy*dy<=20.25f)return 0; return sd_rr(x,y,12,12.5f,9,7.5f,2)<=0||pip(CAMB,4,x,y);}
static int in_pad(float x,float y){   /* 14x19: the body is filled and stroked 1.8 (so it grows .9), the shackle is a 1.8 stroke */
  if(sd_rr(x,y,7,13,6.9f,5.9f,3.1f)<=0)return 1;
  if(y>=5.5f&&y<=8.f)return fabs_(x-3.5f)<=.9f||fabs_(x-10.5f)<=.9f;
  if(y<5.5f){float dx=x-7,dy=y-5.5f;return fabs_(sqrtf_(dx*dx+dy*dy)-3.5f)<=.9f;} return 0;}
void lock_build(void){
  target_layer(&LOCK); memset(LOCK.px,0,LOCK.w*LOCK.h*4);
  char tb[16],db[48],*p;
  int h12=T.h%12; if(!h12)h12=12; p=itoa2(tb,h12,1); *p++=':'; itoa2(p,T.m,2);
  p=db; {const char*s=DAY[wday(T.d,T.mo,T.y)];while(*s)*p++=*s++;} *p++=','; *p++=' '; {const char*s=MON[T.mo];while(*s)*p++=*s++;} *p++=' '; itoa2(p,T.d,1);
  sshape(in_pad,sw*.5f-7.f*PS,13.4f*U,PS,14,19,0xffffff,255);                                 /* .lk-pad */
  float fs=5.2f*U, ls=-.2f*PS, w=tw(0,fs,db,ls);                                              /* .lk-date */
  txt(0,fs,(sw-w)*.5f,22.6f*U+.969f*fs,db,0xffffff,217,ls);
  fs=21.5f*U; ls=-.04f*fs; w=tw(1,fs,tb,ls);                                                  /* .lk-time */
  txt(1,fs,(sw-w)*.5f,27.f*U+.8635f*fs,tb,0xffffff,230,ls);
  float bd=12.8f*U, by=sh-13.f*U-bd*.5f, b1=11.8f*U+bd*.5f, b2=sw-11.8f*U-bd*.5f, is=bd*.46f/24.f; /* .lk-btn */
  circ(b1,by,bd*.5f,0x28282c,115); circ(b2,by,bd*.5f,0x28282c,115);
  sshape(in_flash,b1-12*is,by-12*is,is,24,24,0xffffff,255); sshape(in_cam,b2-12*is,by-12*is,is,24,24,0xffffff,255);
  layer_bounds(&LOCK);
}
