#ifndef BB_CONFIG_H
#define BB_CONFIG_H
/* ------------------------------------------------------------------ settings (same values as the web version) */
#define BOOT_MS        5000    /* how long the progress bar takes (the web comment says ~5 s)                      */
#define BOOT_FADE_MS   400     /* BOOT_FADE_MS: the boot screen fades out over the lock screen                       */
#define AUTO_LOCK_MS   10000   /* AUTO_LOCK_MS: locks again after this long without a touch (0 = off)                */
#define ZONE_CSS_PX    36      /* .zone.bottom height: the swipe-up gesture has to start inside this strip           */
#define SHOW_FPS       1       /* 1: small "fps / ms per frame" readout under the status bar (set 0 to hide)           */
#ifdef __aarch64__
#define SHOW_DEBUG     1       /* ARM first-boot: show the USB diagnostic lines (set 0 once touch works)             */
#define ARM_FB_W       288     /* ARM: screen size. 288x608 = small test size (6x fewer pixels than the J4 panel) for slow/small VM screens. */
#define ARM_FB_H       608     /* For the real phone use 720 x 1480 (ramfb accepts any size; everything is laid out in %, so it scales)      */
#define ARM_TZ_MIN     0       /* ARM: the virtual clock is UTC; add your offset in minutes (e.g. 60 for UTC+1)       */
#else
#define SHOW_DEBUG     0       /* 1: print the USB diagnostic lines at the bottom of the screen                      */
#endif
/* unlock fly-in: the ENTER table of script.js (icons start scaled up about the screen centre and settle on a slightly under-damped spring) */
#define ENT_S0         10.f    /* ENTER.S0: start scale                                                              */
#define ENT_W          20.f    /* ENTER.W                                                                            */
#define ENT_ZETA       .84f    /* ENTER.ZETA: nearer 1 = less bounce                                                 */
#define ENT_END        .7f     /* ENTER.END: seconds until an icon is at rest                                        */
#define ENT_DOCK       .13f    /* ENTER.DOCK: the dock starts rising after this long                                 */
#define ENT_DOCK_Y     120.f   /* ENTER.DOCK_Y: how far below it starts (CSS px)                                     */
#endif
