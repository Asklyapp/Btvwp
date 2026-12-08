/* Blueberry OS - kernel startup.
   The kernel only does the machine-level setup (screen buffer, memory, clock) and then hands over to the UI.
   It does not know about the lock screen, home screen or apps: see ui/ui_main.c. */

#include "screen.h"
#include "heap.h"
#include "timer.h"

void ui_main(void);                                          /* ui/ui_main.c: never returns */

void kmain(struct bootinfo*info){
  bi=info; SW=bi->w; SH=bi->h; bb=(u32*)BB_ADDR;
  heap_init((BB_ADDR+SW*SH*4+4095)&~4095u);
  timer_init();
  ui_main();
}
