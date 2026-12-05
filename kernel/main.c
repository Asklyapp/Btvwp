/* Blueberry OS - kernel.
   Boot screen + lock screen, ported 1:1 from the web build (SlurpOS5: BOOT_SCREEN in script.js, the .lock rules in style.css, L / lockNow / unlock in script.js).
   Everything is laid out in "u" like the web version (u = 1% of the screen width), so it looks the same at any resolution. */

#include "gfx.h"
#include "ui.h"
#include "timer.h"
#include "rtc.h"
#include "pointer.h"
#include "usb.h"

void kmain(struct bootinfo*info){
  bi=info; SW=bi->w; SH=bi->h; bb=(u32*)BB_ADDR;
  PH=SH; sh=PH; sw=sh*9/19; PW=sw; PX=(SW-PW)/2; PY=(SH-PH)/2; SX=PX; SY=PY;
  U=sw/100.f; PS=U/3.9f;
  heap_init((BB_ADDR+SW*SH*4+4095)&~4095u);
  timer_init();
  boot_screen_init();
  boot_draw(); blit(0,0,SW,SH);                              /* the boot screen is up before anything slow starts */
  u32 t0=now_ms();
  rtc(&T);
  wall_init();
  int sth=(int)(14.f*U)+2; layer_make(&LOCK,sw,sh); layer_make(&STI,sw,sth); layer_make(&STT,sw,sth); layer_make(&FPSL,sw,(int)(6.f*U)+2);
  lock_build(); status_build(); clock_build(); home_init();
  mouse_init(); usb_init();
  boot_progress(t0);
  boot_fade_out();
  shell_run();
}
