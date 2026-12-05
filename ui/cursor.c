/* Blueberry OS - pointer dot and presenting */
#include "gfx.h"
#include "ui.h"
#include "pointer.h"

#define CR 18
static int cur_ox=-1,cur_oy=-1;
static void cursor_show(void){
  static u32 tmp[CR*2*CR*2]; int x0=mx-CR,y0=my-CR; PLOT=plot_bb;
  for(int j=0;j<CR*2;j++)for(int i=0;i<CR*2;i++){int X=x0+i,Y=y0+j;tmp[j*CR*2+i]=(X>=0&&Y>=0&&X<SW&&Y<SH)?bb[Y*SW+X]:0;}
  if(mb)circ(mx,my,16,0xffffff,95);
  circ(mx,my,12,0xffffff,70); ring(mx,my,12,2,0xffffff,235); circ(mx,my,3,0xffffff,255);
  blit(x0,y0,CR*2,CR*2);
  for(int j=0;j<CR*2;j++)for(int i=0;i<CR*2;i++){int X=x0+i,Y=y0+j;if(X>=0&&Y>=0&&X<SW&&Y<SH)bb[Y*SW+X]=tmp[j*CR*2+i];}
  cur_ox=mx;cur_oy=my;}
void cursor_move(void){ if(cur_ox>=0)blit(cur_ox-CR,cur_oy-CR,CR*2,CR*2); cur_ox=-1; if(!(touch_only&&!mb))cursor_show(); }
void present(void){ blit(PX-6,PY,PW+12,PH); cur_ox=-1; if(!(touch_only&&!mb))cursor_show(); }
void present_rect(int x,int y,int w,int h){   /* phone-local rectangle only (the live clock icon) */
  if(x<0){w+=x;x=0;} if(y<0){h+=y;y=0;} if(x+w>sw)w=sw-x; if(y+h>sh)h=sh-y; if(w<=0||h<=0)return;
  blit(SX+x,SY+y,w,h); cur_ox=-1; if(!(touch_only&&!mb))cursor_show(); }
