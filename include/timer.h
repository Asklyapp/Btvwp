#ifndef BB_TIMER_H
#define BB_TIMER_H
#include "types.h"
void timer_init(void);
void wait_ms(u32 ms);
u32 now_ms(void);
u32 now_us(void);
#ifdef __aarch64__
static inline void cpu_relax(void){__asm__ volatile("yield");}
#else
static inline void cpu_relax(void){__asm__ volatile("pause");}
#endif
#endif
