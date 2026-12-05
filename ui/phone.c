/* Blueberry OS - phone state
   the lock spring (script.js "const L"), locking and unlocking, drawing the current scene */
#include "config.h"
#include "gfx.h"
#include "ui.h"
#include "timer.h"

/* ================================================================== PHONE STATE: the lock spring (script.js "const L") */
#define SPRING_K 170.f
#define SPRING_D 25.f
int locked=1,unlocking=0,lockingDown=0,lockvis=1,Lmoving=0,Ldone=0;   /* Ldone: 1 = lockingDown ends, 2 = unlock finished */
float Ly=0,Lv=0,Lt=0;                                                  /* position / velocity / target of the lock screen (px, px/s) */
int dirty=1,cdirty=0;                                                  /* cdirty: only the clock icon changed */
struct tm T;
void scene_draw(void){   /* the phone screen for the current state, into bb */
  float q=clampf(-Ly/sh,0,1), a=lockingDown?q:(locked?0.f:1.f), z=1.f+WALL_ZOOM*(1.f-a);   /* (unlocked: the wallpaper stays at 1, homeTo(1)) */
  if(app_active())z=app_wallz();                                                            /* an app window is on screen: the wallpaper zoom follows the window's springs */
  if(!app_covers()){wall_blit(z); home_scene(q);}                                           /* (an app that fills the screen hides both) */
  app_draw();
  if(lockvis)comp(&LOCK,(int)(Ly<0?Ly-.5f:Ly+.5f),(int)((1.f-q*.75f)*256.f));              /* lock.style.opacity = 1 - q * .75 */
  comp(&STI,0,256); if(!locked)comp(&STT,0,256);
  debug_draw();
}

/* ------------------------------------------------------------------ lock / unlock (script.js lockNow, unlock, zone pointer handlers) */
void lock_now(void){
  if(locked)return; if(!app_active()){clock_icon_update(now_ms()); flat_build();}  /* still + blurred copy of the home screen for the way down (with an app open the lock screen slides over the app) */
  entering=0;pd=0; locked=1;unlocking=0;lockingDown=1;lockvis=1; Ly=-(float)sh;Lt=0;Lv=0;Ldone=1;Lmoving=1; dirty=1;}
void unlock_now(float vy,u32 n,u32 nu,u32*idle0){   /* vy in px/ms */
  locked=0;Lt=-sh*1.05f;Lv=-vy*1000.f;unlocking=1;lockingDown=0;Ldone=2;Lmoving=1; *idle0=n; dirty=1;
  clock_icon_update(n); if(!app_state){entering=1;ent_t0=nu;entP=clampi(ifloor(-Ps/sw+.5f),0,pages-1);}   /* enterHome(): the icons of the current page fly in (not when an app is open: unlock(): if (state === 'home') enterHome()) */
}
int spring_step(float dt){   /* returns 1 while still moving. Same integrator and rest test as the web loop() */
  int n=(int)(dt/.004f); if(n*.004f<dt)n++; if(n<1)n=1; float h=dt/n;
  for(int i=0;i<n;i++){Lv+=(-SPRING_K*(Ly-Lt)-SPRING_D*Lv)*h;Ly+=Lv*h;}
  if(fabs_(Lv)>6.f*PS||fabs_(Ly-Lt)>.2f*PS)return 1;
  Ly=Lt;Lv=0; return 0;}
