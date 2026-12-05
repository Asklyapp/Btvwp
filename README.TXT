Blueberry OS 1.5 - boot screen + lock screen + home screen (ported from the web build, SlurpOS5).

BUILD
  make            kernel + boot loader + BlueberryOS.iso   (needs gcc 32-bit target, as, ld, objcopy, python3)
  make clean
  tests/run.sh    render regression test (runs on a PC): draws the screens through the real modules and compares
                  checksums with tests/golden_*.txt.  After an intended visual change: tests/run.sh --update

FOLDERS
  boot/       boot.S = stage loader (loads the kernel above 1 MB, picks the VESA mode), mbr.bin, BOOT.BIN (built from boot.S)
  kernel/     main.c (startup only), entry.S, link.ld (kernel is linked at 0x100000), heap.c, string.c, timer.c (PIT), rtc.c (CMOS clock), util.c
  drivers/    framebuffer.c (back buffer -> video memory), mouse.c (PS/2), usb.c (xHCI / EHCI / UHCI + HID touch/tablet/mouse)
  gfx/        draw.c (shapes), text.c, layer.c (layers + compositing), tex.c (textures + alpha), blur.c
  ui/         boot_screen.c, wallpaper.c, lock_screen.c, status_bar.c, home_screen.c (icons, dock, pager),
              phone.c (lock/unlock state + scene), anim.c (curves), cursor.c, debug_overlay.c, shell.c (main loop, gestures)
  include/    one header per module (ui.h = everything in ui/, config.h = the tweakable numbers)
  assets/     font.c, icons.c (generated), inflate.c
  tools/      mkiso.py, mkiso_xorriso.py, fontgen.py, icongen.py (run these from assets/: they write font.c / icons.c into the current folder)
  tests/      host-side render test

TWEAKS: include/config.h  (SHOW_FPS, BOOT_MS, AUTO_LOCK_MS, ZONE_CSS_PX, SHOW_DEBUG, the ENT_* numbers = the unlock fly-in, same names as ENTER in script.js).

MEMORY MAP: boot loader 0x7C00, kernel 0x100000-0x200000 (max ~1 MB incl. bss), USB DMA 0x200000-0x300000, screen back buffer at 0x400000, heap after it.
Big buffers should be allocated at run time (alloc), not static, so the kernel's bss stays small.

HISTORY
v1.4 smoothness: 120 Hz frame pacing that falls back to 60 Hz, microsecond clock, time-based animation, fast memcpy/memset, only changed pixels are written to video memory, faster icon scaling for the unlock fly-in.
v1.5: tuned for slow/emulated CPUs (UTM SE): clock icon no longer redrawn while moving (8 Hz idle), no per-pixel diff on present, nearest-neighbour fly-in sooner, locked wallpaper cached, fps readout cached, USB poll gap adapts.
v1.5 (this version): new boot loader (kernel above 1 MB, up to ~1 MB size) and the source split into modules. No visual change: the render test output is identical to the old single-file kernel.

ARM64 (v1.6)
  Makefile.arm64   builds build/arm64/BlueberryOS-arm64.Image for the QEMU "virt" machine (needs aarch64-linux-gnu-gcc + binutils).
                   In UTM: new VM > Emulate > Other, architecture ARM64, machine "virt", boot from "Kernel Image" = that file.
                   Display card: virtio-ramfb (or ramfb). USB: keep the default xHCI + tablet. 1 GB RAM is plenty (it needs >= 256 MB).
  platform/qemu_virt/   everything specific to the QEMU virt machine: entry_arm64.S + link_arm64.ld (boot code, page tables, kernel at 0x40080000),
                   arm_boot.c (serial + start), exc.c (red crash screen: K = vector, S = ESR, L = ELR, F = FAR), ramfb.c (screen via fw_cfg), platform.h (addresses)
  Everything else is the same C code as the x86 build; the x86 parts are behind #ifdef __aarch64__ (timer, rtc, mouse, usb PCI access, memcpy, sin/cos).
  Screen size / time zone: ARM_FB_W, ARM_FB_H, ARM_TZ_MIN in include/config.h.

v1.7 (layers, no visual change)
  include/hal.h documents the hardware contract: screen (bootinfo + blit), touch (pointer.h), time (timer.h). ui/ and gfx/ only use those.
  QEMU-only files moved to platform/qemu_virt/. A phone port = a new folder platform/j4core/ that provides the same three things; ui/ and gfx/ stay as they are.
  ARM screen size is set by ARM_FB_W / ARM_FB_H in config.h (720x1480 = the Galaxy J4 Core panel; the earlier UTM crash was a renamed kernel file, not the screen size). Render test still has a 720x1480 case; the three older goldens are unchanged.
  Still mixed with x86 and not moved yet: drivers/usb.c, drivers/mouse.c, kernel/timer.c, kernel/rtc.c (they contain #ifdef __aarch64__ branches).
  v1.7b: touch is now one call for ui/ and the kernel: input_init() / input_poll() (include/pointer.h, drivers/mouse.c). ui/ and kernel/main.c no longer name USB or PS/2.
  v1.7c: VM screen is 360x740 (half of the J4 panel) because UTM SE has no JIT and a full-size screen ran at ~2 fps. Change ARM_FB_W/H in config.h to 720x1480 for the phone.
  v1.7d: VM screen is now 288x608 (smaller window, fewer pixels). Use 720x1480 on the real phone / a fast VM: change ARM_FB_W/H in config.h.

v1.8 (app windows)
Tapping an icon opens an empty app: ui/app_window.c, ported from script.js (launch / goHome / applyWin / dragApp / the home recede springs). The window springs out of
the icon (height leads on the kicked 144 spring, width on the 400 spring), the icon artwork stays pinned square at the top with its bottom edge stretched down to
fill the window ("icon filling") and dissolves into the app, the home screen zooms back and blurs behind it, the wallpaper zooms in. Swipe up from the bottom strip:
the window follows the finger, then shrinks back into its icon (flick or long swipe) while the home screen zooms back. Interrupted moves melt into the normal path.
Apps are plain APP_BG rectangles (include/config.h) until real apps exist. Not ported: Dynamic Island suck-in, widgets, app switcher (the middle swipe range goes home), dock slide.
tests/app_frames.c dumps PPM frames of the animation on a PC (see its header). tests/run.sh has 7 new checks at the end of each golden file.
