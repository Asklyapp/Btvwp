/* Blueberry OS - Galaxy J4 Core start-up (runs after entry.S has the MMU + caches on).
   Finds the screen the bootloader left running by looking for the MDP source-pipe registers (UNVERIFIED on this phone):
   pipe regs: +0x00 SRC_SIZE (h<<16|w), +0x14 SRC0_ADDR, +0x24 SRC_YSTRIDE0, +0x30 SRC_FORMAT, +0x34 SRC_UNPACK_PATTERN. */
#include "types.h"
#include "screen.h"
#include "config.h"

extern void kmain(struct bootinfo*);
extern u32 pgtbl[4096];
u32 j4_fb,j4_pitch,j4_w,j4_h;
static struct bootinfo info;
static inline u32 rd(u32 a){return *(volatile u32*)a;}

static int find(int exact){
  for(u32 a=0x01A04000u;a<0x01A1C000u;a+=4){
    u32 v=rd(a),w=v&0xFFFF,h=v>>16;
    if(exact?(w!=720||h!=1480):(w<240||w>1440||h<400||h>2960))continue;
    u32 addr=rd(a+0x14),ys=rd(a+0x24)&0xFFFF,fmt=rd(a+0x30),un=rd(a+0x34);
    u32 cpp=((fmt>>9)&3)+1;
    if(addr<0x80000000u||addr>=0xC0000000u)continue;
    if(cpp<3||ys<w*cpp||ys>w*4+1024)continue;
    info.fb=addr; info.pitch=ys; info.w=w; info.h=h; info.bpp=cpp*8;
    info.rpos=16; info.gpos=8; info.bpos=0;              /* default: memory order B,G,R(,A) */
    int r=-1,g=-1,b=-1;
    for(int k=0;k<(int)cpp;k++){u32 e=(un>>(8*k))&0xFF; if(e==0)b=8*k; else if(e==1)g=8*k; else if(e==2)r=8*k;}
    if(r>=0&&g>=0&&b>=0){info.rpos=r;info.gpos=g;info.bpos=b;}
    return 1;}
  return 0;}

void j4_main(void){
  if(!find(1)&&!find(0))for(;;)__asm__ volatile("wfe");   /* screen not found: nothing can be drawn */
  j4_fb=info.fb; j4_pitch=info.pitch; j4_w=info.w; j4_h=info.h;
  /* make the screen's memory non-cacheable so the display sees every write without cache maintenance */
  u32 first=info.fb>>20,last=(info.fb+info.pitch*info.h+0xFFFFF)>>20;
  for(u32 s=first;s<=last&&s<4096;s++){
    pgtbl[s]=(s<<20)|0x1C02;
    __asm__ volatile("mcr p15,0,%0,c7,c10,1"::"r"(&pgtbl[s]):"memory");}
  __asm__ volatile("dsb\n mcr p15,0,%0,c8,c7,0\n dsb\n isb"::"r"(0):"memory");
  kmain(&info);
  for(;;)__asm__ volatile("wfe");
}

/* libgcc's divide-by-zero handler calls raise(); there is no libc here, so give it somewhere to land */
int raise(int sig){(void)sig; for(;;)__asm__ volatile("wfe"); return 0;}
