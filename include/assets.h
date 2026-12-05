#ifndef BB_ASSETS_H
#define BB_ASSETS_H
#include "types.h"
extern const int ICON_N,ICON_GRID,ICON_DOCK,ICON_CLOCK,ICON_PX;           /* icons.c (made by icongen.py): the app list and the icon artwork */
extern const char* const ICON_NAME[]; extern const u32 ICON_OFF[]; extern const u8 ICON_Z[];
int inflate_raw(const u8*in,u32 inlen,u8*out,u32 outlen);                  /* inflate.c */
#endif
