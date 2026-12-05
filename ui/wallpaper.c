/* Blueberry OS - wallpaper */
#include "gfx.h"
#include "ui.h"
#include "kstring.h"

/* ================================================================== WALLPAPER (.wallpaper in style.css)
   inset -6% box, three radial gradients over linear-gradient(165deg,#ff5f8f,#5a6cf3 70%). Rendered once; the lock screen shows it zoomed by 1.12
   (paintWall: scale(1 + WALL_ZOOM * (1 - a))). */
u32 *WALL; int BWd,BHt,WOX,WOY; static int xs[4096];
typedef struct{float cx,cy,rx,ry,stop;int r,g,b;}Rad;
void wall_init(void){
  WOX=(int)(sw*.06f+.5f);WOY=(int)(sh*.06f+.5f);BWd=sw+2*WOX;BHt=sh+2*WOY; WALL=alloc(BWd*BHt*4);
  const Rad R[3]={{.40f,1.05f,1.20f,.70f,.70f,0x24,0x1a,0x6b},{.95f,.35f,.80f,.60f,.62f,0x7b,0x8c,0xff},{.15f,.08f,.90f,.60f,.60f,0xff,0xb1,0x99}};  /* bottom layer first */
  float L=BWd*.258819f+BHt*.965926f;
  for(int y=0;y<BHt;y++){float py=y+.5f;
    for(int x=0;x<BWd;x++){float px=x+.5f;
      float t=((px-BWd*.5f)*.258819f+(py-BHt*.5f)*.965926f)/L+.5f; t=t<=0?0:t>=.7f?1:t/.7f;
      float r=255+(0x5a-255)*t,g=0x5f+(0x6c-0x5f)*t,b=0x8f+(0xf3-0x8f)*t;
      for(int i=0;i<3;i++){float dx=(px-R[i].cx*BWd)/(R[i].rx*BWd),dy=(py-R[i].cy*BHt)/(R[i].ry*BHt),q=dx*dx+dy*dy,s2=R[i].stop*R[i].stop;
        if(q<s2){float a=1.f-sqrtf_(q)/R[i].stop; r+=(R[i].r-r)*a;g+=(R[i].g-g)*a;b+=(R[i].b-b)*a;}}
      WALL[y*BWd+x]=(u32)(r+.5f)<<16|(u32)(g+.5f)<<8|(u32)(b+.5f);}}
}
static u32 *WALLZ;
static void wall_samp(float z,u32*dst,int stride){   /* wallpaper at zoom z about the screen centre, rows `stride` pixels apart */
  for(int x=0;x<sw;x++)xs[x]=clampi((int)(BWd*.5f+(x+.5f-sw*.5f)/z),0,BWd-1);
  for(int y=0;y<sh;y++){int yy=clampi((int)(BHt*.5f+(y+.5f-sh*.5f)/z),0,BHt-1);u32*s=&WALL[yy*BWd],*d=&dst[y*stride];for(int x=0;x<sw;x++)d[x]=s[xs[x]];}}
void wall_blit(float z){   /* wallpaper at zoom z about the screen centre, into the phone rectangle of bb */
  if(fabs_(z-1.f)<.0005f){for(int y=0;y<sh;y++)memcpy(&bb[(SY+y)*SW+SX],&WALL[(y+WOY)*BWd+WOX],sw*4);return;}
  if(fabs_(z-1.12f)<.0005f){   /* the locked wallpaper: sampled once, then plain copies */
    if(!WALLZ){WALLZ=alloc(sw*sh*4); wall_samp(1.12f,WALLZ,sw);}
    for(int y=0;y<sh;y++)memcpy(&bb[(SY+y)*SW+SX],&WALLZ[y*sw],sw*4); return;}
  wall_samp(z,&bb[SY*SW+SX],SW);
}
