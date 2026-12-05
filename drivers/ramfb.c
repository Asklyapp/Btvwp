/* Blueberry OS - ramfb (the simple QEMU frame buffer): tell QEMU where our frame buffer is through fw_cfg.
   fw_cfg is big-endian, so every number is byte-swapped on the way in and out. */
#include "platform.h"
#include "io.h"

static inline u32 bs32(u32 v){return __builtin_bswap32(v);}
static inline u16 bs16(u16 v){return __builtin_bswap16(v);}
static void fw_select(u16 sel){*(volatile u16*)(FWCFG_BASE+8)=bs16(sel);}
static void fw_read(void*dst,u32 n){u8*d=dst;while(n--)*d++=*(volatile u8*)FWCFG_BASE;}
static int same(const char*a,const char*b){while(*a&&*a==*b){a++;b++;}return *a==*b;}

struct fw_dma{u32 control;u32 length;u64 address;} __attribute__((aligned(16)));   /* fields are big-endian */
static volatile struct fw_dma dma;
struct ramfb_cfg{u64 addr;u32 fourcc;u32 flags;u32 width;u32 height;u32 stride;} __attribute__((packed));
static struct ramfb_cfg cfg __attribute__((aligned(16)));

static int fw_find(const char*name,u16*sel){
  u32 count; fw_select(0x19); fw_read(&count,4); count=bs32(count);
  for(u32 i=0;i<count&&i<256;i++){
    struct{u32 size;u16 select;u16 reserved;char name[56];} e; fw_read(&e,64);
    if(same(e.name,name)){*sel=bs16(e.select);return 1;}}
  return 0;}

static int fw_write(u16 sel,const void*buf,u32 len){   /* DMA write of a whole fw_cfg file */
  dma.control=bs32(((u32)sel<<16)|0x08u|0x10u);        /* SELECT + WRITE */
  dma.length=bs32(len); dma.address=__builtin_bswap64((u64)(unsigned long)buf);
  __asm__ volatile("dsb sy":::"memory");
  unsigned long a=(unsigned long)&dma;
  *(volatile u32*)(FWCFG_BASE+0x10)=bs32((u32)(a>>32));
  *(volatile u32*)(FWCFG_BASE+0x14)=bs32((u32)a);       /* writing the low half starts the transfer */
  u32 c; int guard=1000000; do{c=bs32(dma.control);}while((c&~1u)&&--guard);
  return !(c&1)&&guard>0;}

int ramfb_init(unsigned long addr,u32 w,u32 h){
  u16 sel; if(!fw_find("etc/ramfb",&sel))return 0;
  cfg.addr=__builtin_bswap64((u64)addr); cfg.fourcc=bs32(0x34325258u);   /* 'XR24' = XRGB8888 */
  cfg.flags=0; cfg.width=bs32(w); cfg.height=bs32(h); cfg.stride=bs32(w*4);
  return fw_write(sel,&cfg,sizeof cfg);}
