/* Blueberry OS - drawing primitives */
#include "gfx.h"

/* ------------------------------------------------------------------ drawing: every shape goes through PLOT */
plotfn PLOT; u32*LP; int LW,LH;
void plot_bb(int x,int y,u32 c,int a){   /* opaque framebuffer, absolute coordinates */
  if(a<=0||x<0||y<0||x>=SW||y>=SH)return; u32*p=&bb[y*SW+x];
  if(a>=255){*p=c;return;}
  u32 d=*p; int ia=255-a;
  int r=((c>>16&255)*a+(d>>16&255)*ia)/255, g=((c>>8&255)*a+(d>>8&255)*ia)/255, b=((c&255)*a+(d&255)*ia)/255;
  *p=r<<16|g<<8|b;}
void plot_lay(int x,int y,u32 c,int a){  /* premultiplied layer, local coordinates */
  if(a<=0||x<0||y<0||x>=LW||y>=LH)return; if(a>255)a=255;
  u32*p=&LP[y*LW+x]; u32 d=*p; int ia=255-a;
  int oa=a+(int)(d>>24)*ia/255, orr=((c>>16&255)*a)/255+(int)(d>>16&255)*ia/255, og=((c>>8&255)*a)/255+(int)(d>>8&255)*ia/255, ob=((c&255)*a)/255+(int)(d&255)*ia/255;
  if(oa>255)oa=255; if(orr>255)orr=255; if(og>255)og=255; if(ob>255)ob=255;
  *p=(u32)oa<<24|(u32)orr<<16|(u32)og<<8|(u32)ob;}
void target_layer(Layer*L){LP=L->px;LW=L->w;LH=L->h;PLOT=plot_lay;}
void rr(float x,float y,float w,float h,float r,u32 c,int a){
  int x0=ifloor(x)-1,y0=ifloor(y)-1,x1=(int)(x+w)+2,y1=(int)(y+h)+2; float cx=x+w/2,cy=y+h/2;
  for(int j=y0;j<y1;j++)for(int i=x0;i<x1;i++){int v=cov(sd_rr(i+.5f,j+.5f,cx,cy,w/2,h/2,r)); if(v)PLOT(i,j,c,v*a/255);} }
void circ(float cx,float cy,float r,u32 c,int a){rr(cx-r,cy-r,2*r,2*r,r,c,a);}
void ring(float cx,float cy,float r,float th,u32 c,int a){
  int x0=ifloor(cx-r-th)-1,x1=(int)(cx+r+th)+2,y0=ifloor(cy-r-th)-1,y1=(int)(cy+r+th)+2;
  for(int j=y0;j<y1;j++)for(int i=x0;i<x1;i++){float dx=i+.5f-cx,dy=j+.5f-cy;int v=cov(fabs_(sqrtf_(dx*dx+dy*dy)-r)-th/2); if(v)PLOT(i,j,c,v*a/255);} }
/* 4x4 super-sampled shapes given as an "inside" test in the SVG's own coordinates (ox,oy: where the SVG's 0,0 lands, s: pixels per SVG unit) */
void sshape(insidefn f,float ox,float oy,float s,float w,float h,u32 c,int a){
  int x0=ifloor(ox)-1,y0=ifloor(oy)-1,x1=(int)(ox+w*s)+2,y1=(int)(oy+h*s)+2;
  for(int y=y0;y<y1;y++)for(int x=x0;x<x1;x++){int n=0;
    for(int j=0;j<4;j++)for(int i=0;i<4;i++){float lx=((x+(i+.5f)*.25f)-ox)/s,ly=((y+(j+.5f)*.25f)-oy)/s; if(f(lx,ly))n++;}
    if(n)PLOT(x,y,c,a*n/16);} }
int pip(const float*p,int n,float x,float y){int in=0;for(int i=0,j=n-1;i<n;j=i++){float xi=p[i*2],yi=p[i*2+1],xj=p[j*2],yj=p[j*2+1];
  if(((yi>y)!=(yj>y))&&(x<(xj-xi)*(y-yi)/(yj-yi)+xi))in=!in;}return in;}
