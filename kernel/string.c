/* Blueberry OS - memset / memcpy
   (the compiler also calls these on its own, so they have to exist) */
#include "types.h"
#if defined(BB_J4)
/* 32-bit ARM: word copies only when both pointers are 4-byte aligned, otherwise bytes (no unaligned 64-bit accesses) */
void *memset(void*d,int c,unsigned n){u8*p=d; u32 v=(u32)(u8)c*0x01010101u;
  while(n&&((unsigned long)p&3)){*p++=(u8)c;n--;}
  u32*q=(u32*)p; while(n>=16){q[0]=v;q[1]=v;q[2]=v;q[3]=v;q+=4;n-=16;} while(n>=4){*q++=v;n-=4;}
  p=(u8*)q; while(n--)*p++=(u8)c; return d;}
void *memcpy(void*d,const void*s,unsigned n){u8*a=d;const u8*b=s;
  if(!(((unsigned long)a|(unsigned long)b)&3)){u32*x=(u32*)a;const u32*y=(const u32*)b;
    while(n>=16){x[0]=y[0];x[1]=y[1];x[2]=y[2];x[3]=y[3];x+=4;y+=4;n-=16;} while(n>=4){*x++=*y++;n-=4;}
    a=(u8*)x;b=(const u8*)y;}
  while(n--)*a++=*b++; return d;}
void *memmove(void*d,const void*s,unsigned n){u8*a=d;const u8*b=s; if(a==b||!n)return d;
  if(a<b||a>=b+n)return memcpy(d,s,n); a+=n;b+=n; while(n--)*--a=*--b; return d;}
int memcmp(const void*x,const void*y,unsigned n){const u8*a=x,*b=y; while(n--){if(*a!=*b)return *a-*b;a++;b++;} return 0;}
#elif defined(__aarch64__)
/* plain C loops (the build uses -fno-tree-loop-distribute-patterns so the compiler does not turn them into calls to themselves).
   Unaligned 64-bit accesses are fine on normal (cached) memory once the MMU is on. */
typedef u64 __attribute__((aligned(1),may_alias)) u64u;
void *memset(void*d,int c,unsigned n){u8*p=d; u64 v=(u64)(u8)c*0x0101010101010101ULL; u64u*q;
  while(n&&((unsigned long)p&7)){*p++=(u8)c;n--;}
  q=(u64u*)p; while(n>=32){q[0]=v;q[1]=v;q[2]=v;q[3]=v;q+=4;n-=32;} while(n>=8){*q++=v;n-=8;}
  p=(u8*)q; while(n--)*p++=(u8)c; return d;}
void *memcpy(void*d,const void*s,unsigned n){u8*a=d;const u8*b=s; u64u*x=(u64u*)a;const u64u*y=(const u64u*)b;
  while(n>=32){x[0]=y[0];x[1]=y[1];x[2]=y[2];x[3]=y[3];x+=4;y+=4;n-=32;} while(n>=8){*x++=*y++;n-=8;}
  a=(u8*)x;b=(const u8*)y; while(n--)*a++=*b++; return d;}
void *memmove(void*d,const void*s,unsigned n){u8*a=d;const u8*b=s; if(a==b||!n)return d;
  if(a<b||a>=b+n)return memcpy(d,s,n); a+=n;b+=n; while(n--)*--a=*--b; return d;}
int memcmp(const void*x,const void*y,unsigned n){const u8*a=x,*b=y; while(n--){if(*a!=*b)return *a-*b;a++;b++;} return 0;}
#else

void *memset(void*d,int c,unsigned n){u8*p=d; u32 v=(u32)(u8)c*0x01010101u; while(n&&((u32)p&3)){*p++=(u8)c;n--;}
  u32 q=n>>2; __asm__ volatile("rep stosl":"+D"(p),"+c"(q):"a"(v):"memory"); n&=3; while(n--)*p++=(u8)c; return d;}
void *memcpy(void*d,const void*s,unsigned n){void*r=d; u32 q=n>>2; __asm__ volatile("rep movsl":"+D"(d),"+S"(s),"+c"(q)::"memory");
  n&=3; u8*a=d;const u8*b=s; while(n--)*a++=*b++; return r;}
#endif
