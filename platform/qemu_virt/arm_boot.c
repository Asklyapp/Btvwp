/* Blueberry OS - ARM64 start-up: serial port, then the screen, then the normal kmain() */
#include "platform.h"
#include "screen.h"
#include "config.h"

extern void kmain(struct bootinfo*);

void uart_putc(char c){ while(*(volatile u32*)(UART_BASE+0x18)&0x20); *(volatile u32*)UART_BASE=(u32)(unsigned char)c; }
void uart_puts(const char*s){ while(*s){ if(*s=='\n')uart_putc('\r'); uart_putc(*s++); } }
void uart_hex(unsigned long v){ for(int s=60;s>=0;s-=4)uart_putc("0123456789abcdef"[(v>>s)&15]); }

static struct bootinfo info;
void arm_main(void){
  uart_puts("Blueberry OS (arm64) starting\n");
  info.fb=(u32)FB_ADDR; info.pitch=ARM_FB_W*4; info.w=ARM_FB_W; info.h=ARM_FB_H; info.bpp=32; info.rpos=16; info.gpos=8; info.bpos=0;
  if(!ramfb_init(FB_ADDR,ARM_FB_W,ARM_FB_H)){
    uart_puts("ramfb not found: in UTM set the display card to virtio-ramfb or ramfb\n");
    for(;;)__asm__ volatile("wfe");
  }
  uart_puts("screen ok\n");
  kmain(&info);
}
