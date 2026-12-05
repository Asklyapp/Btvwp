/* Blueberry OS - layers
   Layers are premultiplied ARGB, screen-local; r0/r1 hold the first/last used x of each row. */
#include "gfx.h"

void layer_make(Layer*L,int w,int h){L->w=w;L->h=h;L->px=alloc(w*h*4);L->r0=alloc(h*2);L->r1=alloc(h*2);}
void layer_bounds(Layer*L){
  for(int y=0;y<L->h;y++){int a=-1,b=-1;u32*r=&L->px[y*L->w];
    for(int x=0;x<L->w;x++)if(r[x]>>24){if(a<0)a=x;b=x;}
    L->r0[y]=a<0?1:a;L->r1[y]=a<0?0:b;}}

void comp(const Layer*L,int ty,int opa){   /* layer over bb, moved down by ty, with opacity opa/256 */
  for(int y=0;y<sh;y++){int ly=y-ty; if(ly<0||ly>=L->h)continue; int a0=L->r0[ly],a1=L->r1[ly]; if(a1<a0)continue;
    u32*s=&L->px[ly*L->w],*d=&bb[(SY+y)*SW+SX];
    for(int x=a0;x<=a1;x++){u32 p=s[x],A=p>>24; if(!A)continue;
      int a2=(int)(A*opa)>>8, r=(int)((d[x]>>16&255)*(255-a2))/255+(int)((p>>16&255)*opa>>8), g=(int)((d[x]>>8&255)*(255-a2))/255+(int)((p>>8&255)*opa>>8), b=(int)((d[x]&255)*(255-a2))/255+(int)((p&255)*opa>>8);
      if(r>255)r=255; if(g>255)g=255; if(b>255)b=255; d[x]=r<<16|g<<8|b;}}
}
