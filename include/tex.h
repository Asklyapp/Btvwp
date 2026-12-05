#ifndef BB_TEX_H
#define BB_TEX_H
#include "types.h"
/* texture compositing: premultiplied ARGB textures into the current target (TD) */
extern u32 *TD; extern int TS,TOX,TOY,TWd,THt,Topq;
extern int *tbx0,*tbx1,*tbw;      /* per-column sampling tables (allocated by home_init) */
void tex_blit(const u32*src,int w,int h,int x,int y,int op);
void tex_draw(const u32*src,int w,int h,float dx,float dy,float dw,float dh,int op,int nn);
#endif
