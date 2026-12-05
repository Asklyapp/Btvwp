#ifndef BB_TEXT_H
#define BB_TEXT_H
#include "types.h"
typedef struct{u32 off;u8 w,h;short xo,yo;u16 adv;}Glyph;
extern const Glyph* const FONTS[2]; extern const u8 fontdata[];
float tw(int f,float size,const char*s,float ls);                     /* width of a string */
void txt(int f,float size,float x,float base,const char*s,u32 c,int a,float ls);   /* draw a string (through PLOT) */
#endif
