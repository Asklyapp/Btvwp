#ifndef BB_SCREEN_H
#define BB_SCREEN_H
#include "types.h"
struct bootinfo{u32 fb,pitch,w,h,bpp,rpos,gpos,bpos;};

/* the screen: bb is the 32-bit back buffer (SW x SH), the "phone" is drawn inside it at (SX,SY), size sw x sh */
extern struct bootinfo *bi; extern u32 *bb; extern int SW,SH;
extern int PX,PY,PW,PH,SX,SY,sw,sh; extern float U,PS;   /* U: 1u in pixels. PS: 1 CSS px of the 390-wide web phone, in pixels */
void blit(int x0,int y0,int w,int h);                   /* back buffer -> video memory */
#ifdef __aarch64__
#define BB_ADDR 0x41000000                              /* ARM: the back buffer lives at RAM_BASE + 16 MB */
#else
#define BB_ADDR 0x400000                                /* the back buffer lives at 4 MB */
#endif
#endif
