/* Blueberry OS - text */
#include "gfx.h"
#include "text.h"

/* ------------------------------------------------------------------ text: the glyph atlases are scaled to any size at run time */
static const int FSRC[2]={64,112};              /* source pixel size of each font (font0 Inter SemiBold, font1 Inter Bold) */
static float gfetch(const Glyph*g,int x,int y){if(x<0||y<0||x>=g->w||y>=g->h)return 0;return fontdata[g->off+y*g->w+x]*(1.f/255.f);}
static float gbil(const Glyph*g,float sx,float sy){
  float fx=sx-.5f,fy=sy-.5f; int ix=ifloor(fx),iy=ifloor(fy); float tx=fx-ix,ty=fy-iy;
  return (gfetch(g,ix,iy)*(1-tx)+gfetch(g,ix+1,iy)*tx)*(1-ty)+(gfetch(g,ix,iy+1)*(1-tx)+gfetch(g,ix+1,iy+1)*tx)*ty;}
float tw(int f,float size,const char*s,float ls){float k=size/FSRC[f],w=0;for(;*s;s++)w+=FONTS[f][(u8)*s&127].adv*(1.f/64.f)*k+ls;return w;}
void txt(int f,float size,float x,float base,const char*s,u32 c,int a,float ls){
  float k=size/FSRC[f]; int nt=k<1.f?(int)(1.f/k+.5f):1; nt=clampi(nt,1,6);
  for(;*s;s++){const Glyph*g=&FONTS[f][(u8)*s&127];
    if(g->w){float gx=x+g->xo*k,gy=base+g->yo*k,gw=g->w*k,gh=g->h*k;
      int x0=ifloor(gx)-1,y0=ifloor(gy)-1,x1=(int)(gx+gw)+2,y1=(int)(gy+gh)+2;
      for(int py=y0;py<y1;py++)for(int px=x0;px<x1;px++){float acc=0;
        for(int j=0;j<nt;j++)for(int i=0;i<nt;i++)acc+=gbil(g,((px+(i+.5f)/nt)-gx)/k,((py+(j+.5f)/nt)-gy)/k);
        int v=(int)(acc/(nt*nt)*a); if(v>0)PLOT(px,py,c,v>255?255:v);} }
    x+=g->adv*(1.f/64.f)*k+ls;} }
