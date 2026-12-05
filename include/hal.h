#ifndef BB_HAL_H
#define BB_HAL_H
/* Blueberry OS - the hardware contract.
   Everything in ui/, gfx/ and the apps talks to the hardware ONLY through these three things.
   A new device (e.g. the Galaxy J4 Core) = a new folder under platform/ that provides them; ui/ and gfx/ do not change.

   1. SCREEN   (screen.h)   struct bootinfo: fb address, pitch (bytes per row), w, h, bpp, colour channel positions.
                            blit(x,y,w,h) copies the back buffer to the screen. Always step by pitch, never w*4.
   2. TOUCH    (pointer.h)  mx,my = position in screen pixels, mb = finger/button down, evd/evu = down/up events.
                            input_init()/input_poll() fill them (drivers/mouse.c lists the devices). A touch driver only has to fill the same variables.
   3. TIME     (timer.h)    now_ms(), now_us(): monotonic clock. Animations run off this, never off frame counts.
   Also needed per device: rtc() (kernel/rtc.c) for the clock and platform/<dev>/ boot code that calls kmain(&bootinfo). */
#include "screen.h"
#include "pointer.h"
#include "timer.h"
#endif
