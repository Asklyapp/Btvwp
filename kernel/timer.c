/* Blueberry OS - timer (x86: PIT, ARM: generic timer) */
#include "timer.h"
#if defined(BB_J4)
/* AArch32 generic timer: CNTPCT via mrrc, CNTFRQ via mrc (19.2 MHz on this chip family if the bootloader left it 0) */
static u64 cfreq;
static inline u64 cnt(void){u32 lo,hi;__asm__ volatile("mrrc p15,0,%0,%1,c14":"=r"(lo),"=r"(hi)::"memory");return ((u64)hi<<32)|lo;}
void timer_init(void){u32 f;__asm__ volatile("mrc p15,0,%0,c14,c0,0":"=r"(f)); cfreq=f?f:19200000ULL;}
u32 now_ms(void){u64 c=cnt();return (u32)((c/cfreq)*1000ULL+(c%cfreq)*1000ULL/cfreq);}
u32 now_us(void){u64 c=cnt();return (u32)((c/cfreq)*1000000ULL+(c%cfreq)*1000000ULL/cfreq);}
void wait_ms(u32 ms){u64 end=cnt()+(u64)ms*cfreq/1000ULL; while(cnt()<end)cpu_relax();}
#elif defined(__aarch64__)
/* the ARM generic counter: CNTPCT_EL0 counts at CNTFRQ_EL0 Hz (62.5 MHz on QEMU) */
static u64 cfreq;
static inline u64 cnt(void){u64 v;__asm__ volatile("mrs %0, cntpct_el0":"=r"(v)::"memory");return v;}
void timer_init(void){__asm__ volatile("mrs %0, cntfrq_el0":"=r"(cfreq)); if(!cfreq)cfreq=62500000ULL;}
u32 now_ms(void){u64 c=cnt();return (u32)((c/cfreq)*1000ULL+(c%cfreq)*1000ULL/cfreq);}
u32 now_us(void){u64 c=cnt();return (u32)((c/cfreq)*1000000ULL+(c%cfreq)*1000000ULL/cfreq);}   /* wraps after ~71 min: only ever use differences */
void wait_ms(u32 ms){u64 end=cnt()+(u64)ms*cfreq/1000ULL; while(cnt()<end)cpu_relax();}
#else
#include "io.h"

/* ------------------------------------------------------------------ timing & rtc */
static void pit_init(void){outb(0x43,0x34);outb(0x40,0);outb(0x40,0);}
static u32 pit_read(void){outb(0x43,0);u32 lo=inb(0x40),hi=inb(0x40);return lo|hi<<8;}
void wait_ms(u32 ms){u32 need=ms*1193,acc=0,prev=pit_read();while(acc<need){u32 cur=pit_read();acc+=(prev-cur)&0xFFFF;prev=cur;}}
static u32 pit_prev,pit_ms,pit_rem;     /* pit_rem: PIT ticks (1193 per ms) not yet turned into whole ms */
u32 now_ms(void){u32 cur=pit_read();pit_rem+=(pit_prev-cur)&0xFFFF;pit_prev=cur;pit_ms+=pit_rem/1193;pit_rem%=1193;return pit_ms;}
u32 now_us(void){now_ms();return pit_ms*1000u+pit_rem*1000u/1193u;}   /* wraps after ~71 min: only ever use differences */
void timer_init(void){pit_init(); pit_prev=pit_read(); pit_ms=0; pit_rem=0;}
#endif
