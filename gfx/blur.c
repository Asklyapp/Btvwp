/* Blueberry OS - box blur */
#include "gfx.h"
#include "blur.h"

/* ---- box blur (3 passes ~ gaussian). ce: 1 = repeat the edge pixels (backdrop-filter), 0 = transparent outside (filter: blur) */
u32 *btmp;                             /* scratch line for the blur (allocated in home_init) */
static inline u32 bget(const u32*a,int n,int stride,int j,int ce){if(j<0){if(!ce)return 0;j=0;}else if(j>=n){if(!ce)return 0;j=n-1;} return a[j*stride];}
static void blur1d(u32*a,int n,int stride,int r,int ce){
  int win=2*r+1,sa=0,sr=0,sg=0,sb=0;
  for(int j=-r;j<=r;j++){u32 p=bget(a,n,stride,j,ce);sa+=p>>24;sr+=p>>16&255;sg+=p>>8&255;sb+=p&255;}
  for(int i=0;i<n;i++){
    btmp[i]=(u32)(sa/win)<<24|(u32)(sr/win)<<16|(u32)(sg/win)<<8|(u32)(sb/win);
    u32 p=bget(a,n,stride,i+r+1,ce),q=bget(a,n,stride,i-r,ce);
    sa+=(int)(p>>24)-(int)(q>>24); sr+=(int)(p>>16&255)-(int)(q>>16&255); sg+=(int)(p>>8&255)-(int)(q>>8&255); sb+=(int)(p&255)-(int)(q&255);}
  for(int i=0;i<n;i++)a[i*stride]=btmp[i];
}
void boxblur(u32*a,int w,int h,float sigma,int ce){
  int r=(int)(sqrtf_(4.f*sigma*sigma+1.f)+.5f)/2; if(r<1)r=1; if(r>2000)r=2000;
  for(int k=0;k<3;k++){for(int y=0;y<h;y++)blur1d(a+y*w,w,1,r,ce); for(int x=0;x<w;x++)blur1d(a+x,h,w,r,ce);}
}
