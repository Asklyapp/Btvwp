#ifndef BB_PLATFORM_H
#define BB_PLATFORM_H
#include "types.h"
/* ARM64 / QEMU "virt" machine: device addresses and the memory map */
#define UART_BASE    0x09000000UL      /* PL011 serial port (debug text) */
#define FWCFG_BASE   0x09020000UL      /* fw_cfg: how the guest talks to QEMU (used to switch on ramfb) */
#define FB_ADDR      0x48000000UL      /* the frame buffer ramfb scans out: RAM_BASE + 128 MB */
/* RAM_BASE 0x40000000 | kernel 0x40080000.. | USB DMA 0x40400000-0x40500000 | back buffer 0x41000000.. | heap after it | frame buffer 0x48000000.. */

void uart_putc(char c); void uart_puts(const char*s); void uart_hex(unsigned long v);
int ramfb_init(unsigned long addr,u32 w,u32 h);       /* 1 = ok */
#endif
