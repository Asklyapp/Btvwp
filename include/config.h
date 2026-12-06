#ifndef BB_CONFIG_H
#define BB_CONFIG_H
/* ------------------------------------------------------------------ settings (same values as the web version) */
#define BOOT_MS        5000    /* how long the progress bar takes (the web comment says ~5 s)                      */
#define BOOT_FADE_MS   400     /* BOOT_FADE_MS: the boot screen fades out over the lock screen                       */
#define AUTO_LOCK_MS   10000   /* AUTO_LOCK_MS: locks again after this long without a touch (0 = off)                */
#define ZONE_CSS_PX    36      /* .zone.bottom height: the swipe-up gesture has to start inside this strip           */
#define SHOW_FPS       1       /* 1: small "fps / ms per frame" readout under the status bar (set 0 to hide)           */
#if defined(__aarch64__) || defined(BB_J4)
#ifdef BB_J4
#define SHOW_DEBUG     0
#else
#define SHOW_DEBUG     1       /* ARM first-boot: show the USB diagnostic lines (set 0 once touch works)             */
#define ARM_FB_W       288     /* ARM: screen size. 288x608 = small test size (6x fewer pixels than the J4 panel) for slow/small VM screens. */
#define ARM_FB_H       608     /* For the real phone use 720 x 1480 (ramfb accepts any size; everything is laid out in %, so it scales)      */
#endif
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
/* app windows (ui/app_window.c): the numbers of script.js */
#define APP_BG         0x000000   /* the colour of an (empty) app screen. The web build's placeholder apps are web pages; here an app is a plain rectangle until real apps exist. */
#define APP_OPEN_K     144.f   /* OPEN.K: the leading axis (height on a phone) opens on this spring ...                                          */
#define APP_OPEN_KY    400.f   /* OPEN.KY: ... the other axis (x / width) on this one                                                          */
#define APP_KICK       15.f    /* OPEN.KICK: start speed of the leading axis = KICK x distance to go (per second)                              */
#define APP_KICKY      1.f     /* OPEN.KICKY: the same for the other axis                                                                       */
#define APP_CLOSE_K    400.f   /* SPRING_K: the window going back into its icon (SPRING_D = 40 = critically damped)                             */
#define APP_CLOSE_KH   500.f   /* SPRING_KH: its height settles faster than its width, so it turns square before it becomes the icon             */
#define HOME_RET_K     35.f    /* HOME_RET_K: the icons zoom back on this spring when the app goes home (percent, critically damped)             */
#define WALL_RET_K     11.f    /* WALL_RET_K: the wallpaper                                                                                       */
#define HOME_OPEN_K    35.f    /* HOME_OPEN_K: the icons are taken back on this spring while an app opens                                         */
#define WALL_OPEN_K    40.f    /* WALL_OPEN_K: the wallpaper                                                                                      */
#define SETTLE_K       300.f   /* SETTLE_K: an interrupted move melts into the normal path at this stiffness                                      */
#define ICON_FADE_END  .55f    /* ICON_FADE.END: the artwork on the opening window is gone once the window has grown this far                     */
#define ICON_FADE_LEN  .43f    /* ICON_FADE.LEN                                                                                                   */
#define WALL_ZOOM      .12f    /* WALL_ZOOM: the wallpaper is zoomed in by this much while an app is open                                         */
#define HOME_AWAY      .88f    /* HOME_AWAY: scale of the home layer (icons + dock) while an app is open                                          */
#define APP_DISPLAY_R  53.04f  /* DR: the display corner radius (CSS px of the 390 wide web phone) while the window moves                         */
#endif
