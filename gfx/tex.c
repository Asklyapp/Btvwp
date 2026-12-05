/* Blueberry OS - texture compositing */
#include "gfx.h"
#include "tex.h"

u32 *TD; int TS,TOX,TOY,TWd,THt,Topq;
#define D255(v) ((((v)+128)+(((v)+128)>>8))>>8)
static inline u32 lerp8(u32 a,u32 b,u32 f){   /* per-channel a+(b-a)*f/256, f 0..256, two channels per multiply */
  u32 rb=(((a&0x00ff00ffu)*(256-f)+(b&0x00ff00ffu)*f)>>8)&0x00ff00ffu;
  u32 ag=((((a>>8)&0x00ff00ffu)*(256-f)+((b>>8)&0x00ff00ffu)*f))&0xff00ff00u; return rb|ag;}
static inline void over(u32*d,u32 s,int op){   /* premultiplied ARGB s over *d, opacity op/256 */
  int a=s>>24,r=s>>16&255,g=s>>8&255,b=s&255;
  if(op>=256&&a==255){*d=Topq?(s&0xffffff):s;return;}
  if(op<256){a=a*op>>8;r=r*op>>8;g=g*op>>8;b=b*op>>8;}
  if(!a)return;
  u32 dv=*d; int ia=255-a;
  if(Topq){r+=D255((int)(dv>>16&255)*ia);g+=D255((int)(dv>>8&255)*ia);b+=D255((int)(dv&255)*ia);
    if(r>255)r=255; if(g>255)g=255; if(b>255)b=255; *d=r<<16|g<<8|b;}
  else{a+=D255((int)(dv>>24)*ia);r+=D255((int)(dv>>16&255)*ia);g+=D255((int)(dv>>8&255)*ia);b+=D255((int)(dv&255)*ia);
    if(a>255)a=255; if(r>255)r=255; if(g>255)g=255; if(b>255)b=255; *d=(u32)a<<24|r<<16|g<<8|b;}
}
void tex_blit(const u32*src,int w,int h,int x,int y,int op){   /* 1:1 at an integer position */
  int x0=x<0?-x:0,y0=y<0?-y:0,x1=w,y1=h; if(x+x1>TWd)x1=TWd-x; if(y+y1>THt)y1=THt-y;
  int tq=Topq;
  for(int j=y0;j<y1;j++){u32*d=&TD[(y+j+TOY)*TS+x+TOX];const u32*s=&src[j*w];
    if(op>=256){for(int i=x0;i<x1;i++){u32 p=s[i],a=p>>24; if(a==255)d[i]=tq?(p&0xffffffu):p; else if(a)over(&d[i],p,256);}}
    else for(int i=x0;i<x1;i++)over(&d[i],s[i],op);}
}
int *tbx0,*tbx1,*tbw;                  /* per-column sampling tables (allocated in home_init: the kernel's bss has to stay small) */
void tex_draw(const u32*src,int w,int h,float dx,float dy,float dw,float dh,int op,int nn){   /* the texture stretched into a float rectangle (bilinear, or nearest when nn) */
  int x0=ifloor(dx),y0=ifloor(dy),x1=ifloor(dx+dw)+1,y1=ifloor(dy+dh)+1;
  if(x0<0)x0=0; if(y0<0)y0=0; if(x1>TWd)x1=TWd; if(y1>THt)y1=THt; if(x1<=x0||y1<=y0||op<=0||x1-x0>sw)return;
  float kx=w/dw,ky=h/dh; int tq=Topq;
  for(int x=x0;x<x1;x++){float sx=(x+.5f-dx)*kx-.5f; int i0,i1,f;
    if(nn){i0=ifloor(sx+.5f);i1=i0;f=0;} else{i0=ifloor(sx);f=(int)((sx-i0)*256.f);i1=i0+1;}
    i0=clampi(i0,0,w-1); i1=clampi(i1,0,w-1); tbx0[x-x0]=i0;tbx1[x-x0]=i1;tbw[x-x0]=f;}
  for(int y=y0;y<y1;y++){float sy=(y+.5f-dy)*ky-.5f; int j0,j1,fy;
    if(nn){j0=ifloor(sy+.5f);j1=j0;fy=0;} else{j0=ifloor(sy);fy=(int)((sy-j0)*256.f);j1=j0+1;}
    j0=clampi(j0,0,h-1); j1=clampi(j1,0,h-1);
    const u32*r0=src+j0*w,*r1=src+j1*w; u32*d=&TD[(y+TOY)*TS+TOX];
    for(int x=x0;x<x1;x++){int a0=tbx0[x-x0],a1=tbx1[x-x0],fx=tbw[x-x0]; u32 p00=r0[a0],p01=r0[a1],p10=r1[a0],p11=r1[a1],s;
      if(!((p00|p01|p10|p11)>>24))continue;
      if(nn)s=p00;
      else{
s=lerp8(lerp8(p00,p01,(u32)fx),lerp8(p10,p11,(u32)fx),(u32)fy);}
      if(op>=256&&(s>>24)==255)d[x]=tq?(s&0xffffffu):s; else over(&d[x],s,op);}}
}
