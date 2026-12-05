/* Blueberry OS - framebuffer output */
#include "screen.h"
#include "kstring.h"

struct bootinfo *bi; u32 *bb; int SW,SH;
int PX,PY,PW,PH,SX,SY,sw,sh; float U,PS;   /* U: 1u in pixels. PS: 1 CSS px of the 390-wide web phone, in pixels */

/* ------------------------------------------------------------------ framebuffer output */
void blit(int x0,int y0,int w,int h){
  if(x0<0){w+=x0;x0=0;} if(y0<0){h+=y0;y0=0;} if(x0+w>SW)w=SW-x0; if(y0+h>SH)h=SH-y0; if(w<=0||h<=0)return;
  u8*fb=(u8*)(unsigned long)bi->fb; int bytes=bi->bpp/8;
  int fast=(bi->bpp==32&&bi->rpos==16&&bi->gpos==8&&bi->bpos==0);
  for(int y=y0;y<y0+h;y++){ u8*row=fb+y*bi->pitch+x0*bytes; u32*src=&bb[y*SW+x0];
    if(fast)memcpy(row,src,w*4);
    else for(int x=0;x<w;x++){u32 c=src[x];u32 r=c>>16&255,g=c>>8&255,b=c&255;
      u32 v=r<<bi->rpos|g<<bi->gpos|b<<bi->bpos;
      if(bytes==4)((u32*)row)[x]=v; else{row[x*3]=v;row[x*3+1]=v>>8;row[x*3+2]=v>>16;}}}
}
