/* Blueberry OS - fps readout and usb diagnostics */
#include "config.h"
#include "gfx.h"
#include "text.h"
#include "util.h"
#include "kstring.h"
#include "ui.h"

char dbgA[64]="usb: starting...",dbgB[64]="",dbgC[64]="no touch report yet";
u32 fps_v,cost_us; Layer FPSL;
void debug_draw(void){
#if SHOW_DEBUG
  PLOT=plot_bb; float f=2.9f*U; int cx=SX+sw/2;
  const char*l[3]={dbgA,dbgB,dbgC}; for(int i=0;i<3;i++){float w=tw(0,f,l[i],0);txt(0,f,cx-w*.5f,SY+sh-6.f*U-(2-i)*3.6f*U,l[i],0xffffff,190,0);}
#endif
#if SHOW_FPS
  {static u32 sf=~0u,sc=~0u; u32 cc=cost_us/100;
   if(fps_v!=sf||cc!=sc){sf=fps_v;sc=cc; char b[40],*p=b; p=itoa2(p,fps_v,1); *p++=' ';*p++='f';*p++='p';*p++='s';*p++=' ';*p++=' '; p=itoa2(p,cc/10,1); *p++='.'; p=itoa2(p,cc%10,1); *p++='m';*p++='s';*p=0;
     target_layer(&FPSL); memset(FPSL.px,0,FPSL.w*FPSL.h*4); txt(0,2.9f*U,3.f*U,.969f*2.9f*U+U,b,0xffffff,200,0); layer_bounds(&FPSL);}
   comp(&FPSL,(int)(14.f*U),256);}
#endif
}
