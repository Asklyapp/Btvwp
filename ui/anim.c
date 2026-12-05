/* Blueberry OS - animation curves */
#include "config.h"
#include "gfx.h"
#include "anim.h"

float bez(float p){   /* CSS "ease" = cubic-bezier(.25,.1,.25,1) */
  float lo=0,hi=1,t=p; for(int i=0;i<22;i++){t=(lo+hi)*.5f;float it=1-t,x=3*it*it*t*.25f+3*it*t*t*.25f+t*t*t; if(x<p)lo=t;else hi=t;}
  float it=1-t; return 3*it*it*t*.1f+3*it*t*t+t*t*t;}
void fly_rect(float x,float y,float w,float h,float s,float*ox,float*oy,float*ow,float*oh){   /* transform-origin = the screen centre */
  float cx=sw*.5f,cy=sh*.5f; *ox=cx+(x-cx)*s;*oy=cy+(y-cy)*s;*ow=w*s;*oh=h*s;}
float ent_curve(float u){   /* ENTER: curve(u) = e^(-zw u) (cos(wd u) + zw/wd sin(wd u)) */
  float zw=ENT_ZETA*ENT_W, wd=ENT_W*sqrtf_(1.f-ENT_ZETA*ENT_ZETA); return expf_(-zw*u)*(cosf_(wd*u)+zw/wd*sinf_(wd*u));}
