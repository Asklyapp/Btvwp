/* Blueberry OS - the UI side's one entry point.
   The kernel (kernel/main.c) sets up memory, the clock and the screen buffer, then calls ui_main() and never comes back.
   Everything from here on (boot screen, lock screen, home screen, apps) lives in ui/ and gfx/, and reaches the hardware
   only through include/hal.h (screen, touch, time) plus alloc() and rtc(). */

#include "gfx.h"
#include "ui.h"
#include "timer.h"
#include "rtc.h"
#include "pointer.h"

void ui_main(void){
  /* lay the phone out inside the screen the kernel gave us */
  PH=SH; sh=PH; sw=sh*9/19; PW=sw; PX=(SW-PW)/2; PY=(SH-PH)/2; SX=PX; SY=PY;
  U=sw/100.f; PS=U/3.9f;
  boot_screen_init();
  boot_draw(); blit(0,0,SW,SH);                              /* the boot screen is up before anything slow starts */
  u32 t0=now_ms();
  rtc(&T);
  wall_init();
  int sth=(int)(14.f*U)+2; layer_make(&LOCK,sw,sh); layer_make(&STI,sw,sth); layer_make(&STT,sw,sth); layer_make(&FPSL,sw,(int)(6.f*U)+2);
  lock_build(); status_build(); clock_build(); home_init(); app_init();
  input_init();
  boot_progress(t0);
  boot_fade_out();
  shell_run();
}
