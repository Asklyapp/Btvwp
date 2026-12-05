#ifndef BB_GFX_H
#define BB_GFX_H
#include "types.h"
#include "mathx.h"
#include "screen.h"
#include "heap.h"

/* ---- layers */
typedef struct{u32*px;int w,h;short*r0,*r1;}Layer;   /* premultiplied ARGB, screen-local coordinates; r0/r1: first/last used x of each row */
void layer_make(Layer*L,int w,int h);
void layer_bounds(Layer*L);
void comp(const Layer*L,int ty,int opa);   /* layer over bb, moved down by ty, with opacity opa/256 */

/* ---- drawing: every shape goes through PLOT */
typedef void (*plotfn)(int,int,u32,int);

extern plotfn PLOT; extern u32*LP; extern int LW,LH;
void plot_bb(int x,int y,u32 c,int a);
void plot_lay(int x,int y,u32 c,int a);
void target_layer(Layer*L);
static inline float sd_rr(float px,float py,float cx,float cy,float hw,float hh,float r){
  float qx=fabs_(px-cx)-(hw-r), qy=fabs_(py-cy)-(hh-r);
  float ax=qx>0?qx:0, ay=qy>0?qy:0, m=qx>qy?qx:qy; if(m>0)m=0;
  return sqrtf_(ax*ax+ay*ay)+m-r;}
static inline int cov(float d){float c=.5f-d; if(c<=0)return 0; if(c>=1)return 255; return (int)(c*255);}
void rr(float x,float y,float w,float h,float r,u32 c,int a);
void circ(float cx,float cy,float r,u32 c,int a);
void ring(float cx,float cy,float r,float th,u32 c,int a);
typedef int (*insidefn)(float,float);
void sshape(insidefn f,float ox,float oy,float s,float w,float h,u32 c,int a);
int pip(const float*p,int n,float x,float y);
#endif
