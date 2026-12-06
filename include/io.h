#ifndef BB_IO_H
#define BB_IO_H
#include "types.h"
#if defined(__aarch64__) || defined(BB_J4)
/* ARM has no port I/O: devices are memory mapped */
static inline u32 mmio_r32(unsigned long a){return *(volatile u32*)a;}
static inline void mmio_w32(unsigned long a,u32 v){*(volatile u32*)a=v;}
#else
/* x86 port I/O */
static inline void outb(u16 p,u8 v){__asm__ volatile("outb %0,%1"::"a"(v),"Nd"(p));}
static inline u8 inb(u16 p){u8 v;__asm__ volatile("inb %1,%0":"=a"(v):"Nd"(p));return v;}
#endif
#endif
