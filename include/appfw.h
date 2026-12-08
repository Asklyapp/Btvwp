#ifndef BB_APPFW_H
#define BB_APPFW_H
#include "types.h"
#include "gfx.h"
/* App framework (framework/app_manager.c): what a system app, and later an installed app, plugs into.
   An app describes itself with an AppDef and never touches the home screen, the window animation or the hardware.
   The framework gives each app its own full-screen layer, asks it to draw into that layer when it says something changed,
   and hands it touches in the app's own coordinates (0,0 = top-left of the app screen).
   Apps may use: appfw.h, kit.h (UI parts), gfx.h + text.h (drawing), rtc.h + timer.h. Nothing else (tools/check_layers.sh checks it). */
enum{APP_TOUCH_DOWN,APP_TOUCH_MOVE,APP_TOUCH_UP};
typedef struct{
  const char*name;                        /* must be the name of the app's home-screen icon (assets/icons.c) */
  u32 bg;                                 /* colour of the window behind the content, 0xRRGGBB */
  int dark_status;                        /* 1: the status bar is drawn dark (for light apps) */
  void (*draw)(void);                     /* draw the whole screen into the current target (sw x sh); called only when a redraw is needed */
  int  (*touch)(int ev,float x,float y);  /* a finger: returns 1 if the screen has to be redrawn */
}AppDef;

/* ---- for apps' register functions */
void appfw_register(const AppDef*app);
void system_apps_register(void);          /* apps/system/system_apps.c: lists every built-in app */

/* ---- for the UI (ui/app_window.c, ui/shell.c) */
void appfw_init(void);
int  appfw_has(int icon);                 /* does the icon's app exist? (apps without a definition stay empty windows) */
u32  appfw_bg(int icon);
int  appfw_dark_status(int icon);
const Layer* appfw_layer(int icon);       /* the app's screen, drawn if it was out of date; 0 if there is no app */
int  appfw_touch(int icon,int ev,float x,float y);
#endif
