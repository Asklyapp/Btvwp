/* Blueberry OS - PS/2 mouse */
#include "types.h"
#include "io.h"
#include "mathx.h"
#include "screen.h"
#include "pointer.h"
#include "usb.h"

/* ------------------------------------------------------------------ pointer (PS/2 + USB) and the little pointer dot */
int mx,my,mb,pb,evd,evu,touch_only;
#ifdef __aarch64__
/* no PS/2 on the ARM "virt" machine: the pointer comes from the USB tablet (usb.c) */
void mouse_init(void){mx=SX+sw/2; my=SY+sh*60/100;}
int mouse_poll(void){return 0;}
#else
static int mi; static u8 mpkt[3];
static void kw_in(void){int g=200000;while((inb(0x64)&2)&&g--);}
static void kw_out(void){int g=200000;while(!(inb(0x64)&1)&&g--);}
static void mouse_cmd(u8 v){kw_in();outb(0x64,0xD4);kw_in();outb(0x60,v);kw_out();if(inb(0x64)&1)inb(0x60);}
void mouse_init(void){
  kw_in();outb(0x64,0xA8);
  kw_in();outb(0x64,0x20);kw_out();u8 st=inb(0x60);st|=2;st&=~0x20;
  kw_in();outb(0x64,0x60);kw_in();outb(0x60,st);
  mouse_cmd(0xF6);mouse_cmd(0xF4);
  int g=64;while((inb(0x64)&1)&&g--)inb(0x60);
  mx=SX+sw/2; my=SY+sh*60/100; mi=0;}
int mouse_poll(void){
  int ch=0,n=0;
  while((inb(0x64)&1)&&n++<32){ u8 st=inb(0x64); u8 d=inb(0x60);
    if(!(st&0x20))continue;
    if(mi==0&&!(d&8))continue;
    mpkt[mi++]=d;
    if(mi==3){ mi=0; if(mpkt[0]&0xC0)continue;
      int dx=(int)mpkt[1]-((mpkt[0]<<4)&0x100), dy=(int)mpkt[2]-((mpkt[0]<<3)&0x100);
      mx=clampi(mx+dx,SX,SX+sw-1); my=clampi(my-dy,SY,SY+sh-1); mb=mpkt[0]&1; if(mb&&!pb)evd=1; if(!mb&&pb)evu=1; pb=mb; ch=1; } }
  return ch;}
#endif

/* ------------------------------------------------------------------ the generic input entry (see pointer.h): a new device adds its poll call here */
void input_init(void){mouse_init(); usb_init();}
int input_poll(void){int got=mouse_poll(); got|=usb_poll(); return got;}
