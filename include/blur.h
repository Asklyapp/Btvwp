#ifndef BB_BLUR_H
#define BB_BLUR_H
#include "types.h"
extern u32 *btmp;                 /* scratch line (allocated by home_init) */
void boxblur(u32*a,int w,int h,float sigma,int ce);
#endif
