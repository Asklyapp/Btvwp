#ifndef BB_ANIM_H
#define BB_ANIM_H
float bez(float p);                         /* CSS "ease" */
void fly_rect(float x,float y,float w,float h,float s,float*ox,float*oy,float*ow,float*oh);
float ent_curve(float u);                   /* the unlock fly-in spring */
#endif
