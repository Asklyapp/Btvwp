#ifndef BB_UI_H
#define BB_UI_H
#include "types.h"
#include "gfx.h"
#include "rtc.h"

/* ---- boot screen (ui/boot_screen.c) */
void boot_screen_init(void);
void boot_draw(void);
void boot_progress(u32 t0);       /* runs the progress bar until BOOT_MS have passed */
void boot_fade_out(void);         /* fades the boot screen out over the lock screen */

/* ---- wallpaper (ui/wallpaper.c) */
extern u32 *WALL; extern int BWd,BHt,WOX,WOY;
void wall_init(void);
void wall_blit(float z);

/* ---- lock screen / status bar (ui/lock_screen.c, ui/status_bar.c) */
extern Layer LOCK,STI,STT;
void lock_build(void);
void status_build(void);
void clock_build(void);
void status_set_dark(int dark);   /* dark status bar for light apps */

/* ---- phone state: the lock spring (ui/phone.c) */
extern int locked,unlocking,lockingDown,lockvis,Lmoving,Ldone;   /* Ldone: 1 = lockingDown ends, 2 = unlock finished */
extern float Ly,Lv,Lt;                                           /* position / velocity / target of the lock screen (px, px/s) */
extern int dirty,cdirty;                                         /* cdirty: only the clock icon changed */
extern struct tm T;
void scene_draw(void);                                           /* the phone screen for the current state, into bb */
void lock_now(void);
void unlock_now(float vy,u32 n,u32 nu,u32*idle0);
int spring_step(float dt);

/* ---- home screen (ui/home_screen.c) */
#define IPX 128                 /* artwork size                                                                      */
#define PER 20                  /* MAX_ROWS (5) x COLS (4): icons per page                                           */
typedef struct{u32*hi,*lo,*art;Layer l1,l3;int lx,ly,lw,lh,gx,gy;}Ico;   /* hi: artwork + rounded mask / lo: at layout size / art: the plain square artwork (the app window pins it to its top) / l1,l3: label at 1x and 3x / g: position */
extern Ico IC[40]; extern int IW,pages;
extern float Ps,Pt,Pv; extern int Pmov;                                      /* the pager: position / target / velocity (px) */
extern int pd,pdr; extern float pdx0,pdsx,pdlx,pdv; extern u32 pdlt;         /* page drag */
extern int entering,entP; extern u32 ent_t0,NOW;                             /* the unlock fly-in */
void home_init(void);
void home_scene(float q);
void flat_build(void);
int home_ox(void);
float band(float x);
int pspring(float dt);
void clock_icon_update(u32 n);
void flat_sharp(void);                          /* re-draw only the sharp copy (icons that were hidden come back) */
void flat_refresh(void);                        /* rebuild the copies if the page or the hidden icons changed since they were made */
void flat_hide(int i,int on);                   /* leave icon i's artwork out of the copies (its window is open); the label stays */
int  home_hit(int x,int y);                     /* icon under a phone-local point, -1 for none */
void home_icon_rect(int i,float*x,float*y,float*s);   /* layout rect of icon i (pager offset included) */
void home_snap_to(int i);                       /* scrollToIcon(): put the pager on the page of icon i, no animation */

/* ---- app windows (ui/app_window.c): script.js launch / goHome / applyWin / dragApp / homeRecede ... */
extern int app_state;                  /* 0 = home, 1 = an app is open (or opening) */
void app_init(void);
int  app_active(void);                 /* a window is on screen, or the home screen is still easing back */
int  app_busy(void);                   /* something is still moving */
int  app_covers(void);                 /* an app fills the whole screen: nothing behind it needs drawing */
float app_homeK(void),app_sharp(void),app_wallz(void);   /* home layer scale / how sharp it is (rest = blurred copy) / wallpaper zoom */
void app_launch(int icon);
void app_go_home(const float*vel,float vy);              /* vel: x,y,w,h,r in px/s (from a finger) or NULL */
void app_step(float dt);
void app_draw(void);                   /* the windows, over the home screen */
void app_drag_begin(void);             /* finger down on the bottom strip */
void app_drag(float dx,float dy,u32 now_ms);             /* finger moved (dy > 0 = up) */
void app_release(float dy,float vy,u32 now_ms);          /* finger up; vy in px/ms, up = positive */
int  app_touch(int ev,float x,float y);                  /* finger inside an open app (APP_TOUCH_* of appfw.h, app-local px): -1 not delivered, 0 ok, 1 ok + redraw */

/* ---- pointer dot and presenting (ui/cursor.c) */
void cursor_move(void);
void present(void);
void present_rect(int x,int y,int w,int h);

/* ---- fps / usb debug overlay (ui/debug_overlay.c) */
extern u32 fps_v,cost_us; extern Layer FPSL;
extern char dbgA[64],dbgB[64],dbgC[64];
void debug_draw(void);

/* ---- the main loop (ui/shell.c) and the UI entry point (ui/ui_main.c) */
void shell_run(void);
void ui_main(void);                             /* called once by the kernel (kernel/main.c); never returns */
#endif
