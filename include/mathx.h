#ifndef BB_MATHX_H
#define BB_MATHX_H
/* small math helpers (x87 sin/cos, no libm) */
static inline float fabs_(float a){return a<0?-a:a;}
static inline float clampf(float v,float lo,float hi){return v<lo?lo:v>hi?hi:v;}
static inline int clampi(int v,int lo,int hi){return v<lo?lo:v>hi?hi:v;}
static inline int ifloor(float v){int i=(int)(v+16384.f)-16384;return i;}
static inline float sqrtf_(float v){return __builtin_sqrtf(v);}
#if defined(__aarch64__) || defined(BB_J4)
/* no x87 here: range-reduce to [-pi/2,pi/2], then a Taylor series (error < 1e-7) */
static inline float sinf_(float x){
  const float P=3.14159265f,TP=6.28318531f,ITP=.15915494f;
  float q=x*ITP; q+=(q>=0.f)?.5f:-.5f; x-=TP*(float)(int)q;
  if(x>P*.5f)x=P-x; else if(x<-P*.5f)x=-P-x;
  float x2=x*x;
  return x*(1.f+x2*(-1.6666667e-1f+x2*(8.3333333e-3f+x2*(-1.9841270e-4f+x2*(2.7557319e-6f+x2*(-2.5052108e-8f))))));}
static inline float cosf_(float x){return sinf_(x+1.57079633f);}
#else
static inline float sinf_(float x){double r;__asm__("fsin":"=t"(r):"0"((double)x));return (float)r;}   /* x87 */
static inline float cosf_(float x){double r;__asm__("fcos":"=t"(r):"0"((double)x));return (float)r;}
#endif
static inline float expf_(float x){if(x<-80.f)return 0.f; float y=x*(1.f/64.f); float e=1.f+y*(1.f+y*(.5f+y*(1.f/6.f+y*(1.f/24.f+y*(1.f/120.f))))); for(int i=0;i<6;i++)e*=e; return e;}   /* e^(x/64) to the 64th */
#endif
