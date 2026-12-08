/* Blueberry OS - app windows
   Tap an icon and the window springs out of it: the icon's artwork stays pinned square at the top of the window while its bottom edge is stretched down
   to fill the rest ("icon filling"), the artwork dissolves into the app, and the home screen (icons, dock, wallpaper) recedes and blurs behind it.
   Swipe up from the bottom strip: the window follows the finger, then shrinks back into its icon while the home screen zooms back.
   Ported 1:1 from script.js: launch(), goHome(), applyWin(), dragApp(), the bottom-zone pointerup rules, and the home-screen coupling
   (homeRecede / homeReturn / homeDrag / homeFollow / homeTo / paintH with the HS, WS and OFF springs) and loop() (the spring integrator).
   Not ported (they do not exist in Blueberry yet): the Dynamic Island suck-in, widgets, the app switcher, the dock slide.
   The apps are empty placeholders for now: a window is a plain APP_BG rectangle. */
#include "config.h"
#include "gfx.h"
#include "ui.h"
#include "assets.h"
#include "timer.h"
#include "kstring.h"
#include "appfw.h"
#include "tex.h"

static inline float minf(float a,float b){return a<b?a:b;}
static inline float maxf(float a,float b){return a>b?a:b;}
static inline int mini(int a,int b){return a<b?a:b;}
static inline int maxi(int a,int b){return a>b?a:b;}
static inline float lerpf(float a,float b,float t){return a+(b-a)*t;}

/* ================================================================== springs (script.js: movers, loop, kick) */
#define NAX 6
enum{AX,AY,AW,AH,AR,AO};                                   /* a window's six springs: x y w h corner-radius opacity (R() in script.js) */
typedef struct{float s[NAX],t[NAX],v[NAX],K[NAX],D[NAX];int n;}Mov;   /* position / target / velocity / stiffness / damping per axis */
static void mov_init(Mov*m,int n,float K){m->n=n;for(int i=0;i<NAX;i++){m->s[i]=m->t[i]=m->v[i]=0.f;m->K[i]=K;m->D[i]=2.f*sqrtf_(K);}}
static void mov_k(Mov*m,int i,float K){m->K[i]=K;m->D[i]=2.f*sqrtf_(K);}
static int mov_step(Mov*m,float dt,float u){   /* returns 1 while moving. Same integrator and rest test as loop(): 4 ms sub-steps; u = the unit of the rest test (PS for pixels, 1 for percent) */
  int n=(int)(dt/.004f); if(n*.004f<dt)n++; if(n<1)n=1; float h=dt/n; int rest=1;
  for(int k=0;k<m->n;k++){
    for(int i=0;i<n;i++){m->v[k]+=(-m->K[k]*(m->s[k]-m->t[k])-m->D[k]*m->v[k])*h;m->s[k]+=m->v[k]*h;}
    if(fabs_(m->v[k])>6.f*u||fabs_(m->s[k]-m->t[k])>.2f*u)rest=0;}
  if(rest){for(int k=0;k<m->n;k++){m->s[k]=m->t[k];m->v[k]=0.f;} return 0;}
  return 1;}

/* ================================================================== the windows */
typedef struct{
  Mov m,B;                       /* m: the window (x y w h r o). B: how it LOOKS: k (island, unused) and c (closing look), percent, K 300 */
  int init,on,onB,vis,closing,grid,done,id,z;   /* vis: not 'gone'. done: 1 = the close-finished step is pending */
  float icx,icy,icw,ich,icr,icP; /* w.ic: layout rect of the icon it opens from / closes into; icP: the pager offset when that was measured */
}Win;
static Win WIN[40];
int app_state=0;                 /* script.js state: 0 = 'home', 1 = 'app' */
static int cur=-1,focus=-1,zc=10;   /* cur: the open app. focus: the window that drives the home screen (stays set while it closes) */

/* ---- the home screen's coupling to the window: script.js "hmode" (null / 'open' / 'ret' / 'drag') with the soft springs HS (icons), WS (wallpaper) and OFF (melting difference) */
static Mov HS,WS,OFF; static int HSon,WSon,OFFon,hmode,resync;   /* hmode: 0 = nobody animates it, 1 = open, 2 = ret, 3 = drag */
static struct{float a,w,f;}shown={100.f,100.f,100.f};            /* what is painted (percent): icon zoom, wallpaper zoom, sharpness of the icons */
static struct{float a,f;}winh={100.f,100.f};                     /* what the window says while it drives (percent) */
float app_homeK(void){return HOME_AWAY+(1.f-HOME_AWAY)*shown.a/100.f;}
float app_wallz(void){return 1.f+WALL_ZOOM*(1.f-shown.w/100.f);}
float app_sharp(void){return shown.f/100.f;}
static float fade_of_a(float a){return clampf((a/100.f-.12f)/.88f,0.f,1.f)*100.f;}   /* opening: the sharp icons melt into the blurred copy over the whole slow recede */
static void hbase(float*a,float*w,float*f){
  if(hmode==1){*a=HS.s[0];*w=WS.s[0];*f=fade_of_a(HS.s[0]);}
  else if(hmode==2){*a=HS.s[0];*w=WS.s[0];*f=winh.f;}
  else{*a=winh.a;*w=winh.a;*f=winh.f;}}
static void paint_h(void){
  if(resync||!hmode)return;
  float a,w,f; hbase(&a,&w,&f);
  shown.a=clampf(a+OFF.s[0],0.f,100.f); shown.w=clampf(w+OFF.s[1],0.f,100.f); shown.f=clampf(f+OFF.s[2],0.f,100.f);
  if(hmode==3){HS.s[0]=shown.a;WS.s[0]=shown.w;HS.v[0]=WS.v[0]=0.f;}}   /* (the soft springs always start from what is painted) */
static void resync_now(void){   /* the normal path just changed: the difference to what is painted becomes the thing that melts away */
  float a,w,f; hbase(&a,&w,&f);
  OFF.s[0]=shown.a-a;OFF.s[1]=shown.w-w;OFF.s[2]=shown.f-f; OFF.v[0]=OFF.v[1]=OFF.v[2]=0.f; resync=0; OFFon=1; paint_h();}
static void home_mode(int m){hmode=m;resync=1;}
static void set_k(Mov*m,float K){mov_k(m,0,K);}
static void home_done(void){if(hmode==2&&!HSon&&!WSon&&!OFFon)hmode=0;}
static void home_return(void){   /* an app is going home: the zoom eases back by itself; the springs keep whatever position and speed they have */
  float a=shown.a,w=shown.w; home_mode(2); set_k(&HS,HOME_RET_K); set_k(&WS,WALL_RET_K);
  if(!HSon)HS.s[0]=a; if(!WSon)WS.s[0]=w;
  HS.t[0]=WS.t[0]=100.f; HSon=WSon=1;}
static void home_recede(void){   /* an app is opening from the Home Screen: taken back slowly, nothing restarts */
  float a=shown.a,w=shown.w; home_mode(1); set_k(&HS,HOME_OPEN_K); set_k(&WS,WALL_OPEN_K);
  if(!HSon)HS.s[0]=a; if(!WSon)WS.s[0]=w;
  HS.t[0]=WS.t[0]=0.f; resync_now(); HSon=WSon=1;}
static void home_drag(void){
  if(hmode==3)return;
  float a=shown.a,w=shown.w; home_mode(3); HSon=WSon=0; HS.s[0]=a; WS.s[0]=w; HS.v[0]=WS.v[0]=0.f;}
static void home_follow(float p){   /* the window tells the Home Screen where it is (while a finger drags it and while it closes) */
  float a=1.f-clampf((p-.08f)/.55f,0.f,1.f); winh.a=a*100.f; winh.f=clampf((a-.5f)/.5f,0.f,1.f)*100.f;
  if(resync)resync_now(); else paint_h();}
static void ret_stop(void){hmode=0;resync=0;HSon=WSon=OFFon=0;for(int i=0;i<3;i++)OFF.s[i]=OFF.v[i]=0.f;}
static void home_to(float a){   /* sets the Home Screen straight to a. The springs are told where it is, so they never fight it. */
  float sharp=clampf((a-.5f)/.5f,0.f,1.f),A=a*100.f;
  ret_stop(); HS.s[0]=HS.t[0]=WS.s[0]=WS.t[0]=A; HS.v[0]=WS.v[0]=0.f; shown.a=shown.w=A; shown.f=sharp*100.f;}

/* ---- window helpers */
static void win_init(Win*w,int id){mov_init(&w->m,NAX,APP_CLOSE_K);mov_init(&w->B,2,300.f);w->id=id;w->init=1;}
static void set_spring(Win*w,int open){   /* script.js setSpring(): open = the slow kicked springs, otherwise the critically damped close springs */
  Mov*m=&w->m;
  if(open){for(int i=0;i<NAX;i++)mov_k(m,i,APP_OPEN_K);
    if(sh>sw){mov_k(m,AX,APP_OPEN_KY);mov_k(m,AW,APP_OPEN_KY);}      /* a portrait screen is led by its HEIGHT: x / w are the fast axes */
    else{mov_k(m,AY,APP_OPEN_KY);mov_k(m,AH,APP_OPEN_KY);}}
  else{for(int i=0;i<NAX;i++)mov_k(m,i,APP_CLOSE_K); mov_k(m,AH,APP_CLOSE_KH);}}
static void set_blend(Win*w,float k,float c,int instant){   /* setBlend(): the look blend springs to (k, c) */
  Mov*b=&w->B; b->t[0]=k;b->t[1]=c;
  if(instant){b->s[0]=k;b->s[1]=c;b->v[0]=b->v[1]=0.f;w->onB=0;} else w->onB=1;}
static void win_set_now(Win*w,float x,float y,float ww,float hh,float r,float o){   /* setNow() */
  float t[NAX]={x,y,ww,hh,r,o}; for(int i=0;i<NAX;i++){w->m.s[i]=w->m.t[i]=t[i];w->m.v[i]=0.f;} w->on=0;}
static void win_go(Win*w,float x,float y,float ww,float hh,float r,float o){   /* go(): new target, the window keeps its position and speed */
  float t[NAX]={x,y,ww,hh,r,o}; for(int i=0;i<NAX;i++)w->m.t[i]=t[i]; w->on=1;}
static float win_p(const Win*w){return clampf((w->m.s[AW]-w->icw)/((float)sw-w->icw),0.f,1.f);}   /* winP(): how far open (0 = the icon, 1 = full width) */
static void icon_rect(Win*w,int id){float x,y,s; home_icon_rect(id,&x,&y,&s); w->icx=x;w->icy=y;w->icw=s;w->ich=s;w->icr=s*.225f;w->grid=id<ICON_GRID;w->icP=Ps;}   /* iconRect(): an icon's corner is 22.5% of its size */
static void couple_home(void){   /* the focus window's part of applyWin(): who drives the Home Screen right now */
  if(focus>=0&&WIN[focus].vis){
    float p=win_p(&WIN[focus]);
    if(hmode==1){}                                                  /* the opening springs own the Home Screen: the window only covers it */
    else if(hmode)home_follow(p);
    else home_to(1.f-clampf((p-.08f)/.55f,0.f,1.f));}
  paint_h();}

/* ---- app content (framework/app_manager.c): an app with a definition draws its own screen into a layer; the window shows it once it is mostly open */
static int st_dark_now;                                   /* 1: the status bar is currently drawn dark (a light app is open) */
static void sync_status(void){
  int want=0; if(!locked&&focus>=0&&WIN[focus].vis&&appfw_dark_status(focus)&&win_p(&WIN[focus])>.8f)want=1;
  if(want!=st_dark_now){st_dark_now=want; status_set_dark(want);}}
int app_touch(int ev,float x,float y){   /* a finger inside an open app: -1 = not delivered (no app, or the window is moving), 0 = ok, 1 = ok and the screen must be redrawn */
  if(cur<0||!appfw_has(cur))return -1; const Win*w=&WIN[cur];
  if(!w->vis||w->on||w->m.s[AW]<sw-.5f||w->m.s[AH]<sh-.5f)return -1;
  return appfw_touch(cur,ev,x,y)?1:0;}

void app_init(void){
  appfw_init(); st_dark_now=0;
  for(int i=0;i<40;i++)WIN[i].init=0;
  mov_init(&HS,1,HOME_RET_K);mov_init(&WS,1,WALL_RET_K);mov_init(&OFF,3,SETTLE_K);
  HS.s[0]=HS.t[0]=WS.s[0]=WS.t[0]=100.f; app_state=0;cur=focus=-1;hmode=0;resync=0;HSon=WSon=OFFon=0;
  shown.a=shown.w=shown.f=100.f; winh.a=winh.f=100.f;}
int app_active(void){for(int i=0;i<ICON_N&&i<40;i++)if(WIN[i].vis)return 1; return hmode!=0;}
int app_busy(void){
  for(int i=0;i<ICON_N&&i<40;i++)if(WIN[i].vis&&(WIN[i].on||WIN[i].onB))return 1;
  return HSon||WSon||OFFon;}

/* ================================================================== launch / go home (script.js launch(), goHome()) */
static void close_done(Win*w){   /* w.done of goHome() */
  w->closing=0; set_blend(w,0.f,0.f,1); w->vis=0; flat_hide(w->id,0); w->done=0;
  if(focus==w->id){focus=-1; if(hmode!=2)home_to(1.f);}
  flat_sharp();}                 /* the sharp home screen shows the icon again (the blurred copy keeps it hidden, like homeB) */
void app_launch(int id){
  if(locked||app_state||id<0||id>=ICON_N||id>=40)return;
  Win*w=&WIN[id]; if(!w->init)win_init(w,id);
  appfw_layer(id);                                                        /* an app with a definition draws its screen now, not in the middle of the animation */
  home_snap_to(id); icon_rect(w,id);                                      /* scrollToIcon(), iconRect() */
  clock_icon_update(now_ms()); flat_hide(id,1); flat_build();             /* refreshBlur(id), hideIcon(id,true) */
  w->closing=0; set_spring(w,1); set_blend(w,0.f,0.f,0);
  home_recede();                                                          /* homeRecede() */
  w->vis=1; float k0=app_homeK(),W=(float)sw,H=(float)sh;                 /* starts exactly on the icon as it is drawn right now */
  win_set_now(w,W*.5f+(w->icx-W*.5f)*k0,H*.5f+(w->icy-H*.5f)*k0,w->icw*k0,w->ich*k0,w->icr*k0,100.f);
  w->z=++zc; app_state=1; cur=focus=id; w->done=0;
  float kx=sh>sw?APP_KICKY:APP_KICK, ky=sh>sw?APP_KICK:APP_KICKY;         /* (the kick goes with the leading axis) */
  win_go(w,0.f,0.f,W,H,0.f,100.f);
  w->m.v[AX]=kx*(0.f-w->m.s[AX]); w->m.v[AW]=kx*(W-w->m.s[AW]); w->m.v[AY]=ky*(0.f-w->m.s[AY]); w->m.v[AH]=ky*(H-w->m.s[AH]);
  if(!mov_step(&w->m,.016f,PS))w->on=0;                                   /* go(..., lead 16): the first painted frame is already moving */
  couple_home();}
void app_go_home(const float*vel,float vy){
  if(cur<0)return; Win*w=&WIN[cur]; int id=cur;
  home_snap_to(id); icon_rect(w,id); flat_refresh();                      /* scrollToIcon(), iconRect(), refreshBlur() */
  set_spring(w,0); app_state=0; focus=cur; cur=-1;
  w->closing=1; set_blend(w,0.f,100.f,0); w->done=1;
  home_return(); home_follow(win_p(w));
  win_go(w,w->icx,w->icy,w->icw,w->ich,w->icr,100.f);
  if(vel){for(int i=0;i<5;i++)w->m.v[i]=vel[i];} else if(vy!=0.f)w->m.v[AY]=vy;}   /* go(w, R(icon), v): a number is the y speed, an object sets the speeds it names */

/* ================================================================== the frame step (script.js loop()) */
void app_step(float dt){
  for(int i=0;i<ICON_N&&i<40;i++){Win*w=&WIN[i]; if(!w->vis)continue;
    if(w->on&&!mov_step(&w->m,dt,PS)){w->on=0; if(w->done){w->done=0; close_done(w);}}
    if(w->onB&&!mov_step(&w->B,dt,1.f))w->onB=0;}
  if(HSon&&!mov_step(&HS,dt,1.f)){HSon=0;home_done();}
  if(WSon&&!mov_step(&WS,dt,1.f)){WSon=0;home_done();}
  if(OFFon&&!mov_step(&OFF,dt,1.f)){OFFon=0;home_done();}
  couple_home();}

/* ================================================================== a finger on the bottom strip (script.js zone pointer handlers, dragApp()) */
static struct{int hasd0,haspr;float d0[NAX],pr[5],pv[5];u32 prt;}G;
void app_drag_begin(void){G.hasd0=0;G.haspr=0;for(int i=0;i<5;i++)G.pv[i]=0.f;}
void app_drag(float dx,float dy,u32 now){   /* dragApp(): the window follows the finger; it carries on from exactly the pose it has RIGHT NOW (it may still be opening) */
  if(cur<0||dy<=0.f)return; Win*w=&WIN[cur];
  if(!G.hasd0){w->on=0;home_drag();for(int i=0;i<NAX;i++)G.d0[i]=w->m.s[i];G.hasd0=1;}
  const float*d=G.d0; float p=clampf(dy/(sh*.6f),0.f,1.f),sc=1.f-.5f*p,ww=d[AW]*sc,hh=d[AH]*sc;
  float r[5]={d[AX]+(d[AW]-ww)*.5f+dx*.8f, d[AY]+(d[AH]-hh)*.5f-dy*.35f, ww, hh,
              lerpf(lerpf(d[AR],APP_DISPLAY_R*PS,clampf(p*8.f,0.f,1.f)),32.f*PS,p)};
  if(!G.haspr){for(int i=0;i<5;i++)G.pr[i]=r[i];G.prt=now;G.haspr=1;}
  else if(now-G.prt>=6){float t=(float)(now-G.prt)*.001f; for(int i=0;i<5;i++){G.pv[i]=.5f*((r[i]-G.pr[i])/t)+.5f*G.pv[i];G.pr[i]=r[i];} G.prt=now;}   /* speed is measured at most every 6 ms */
  win_set_now(w,r[0],r[1],r[2],r[3],r[4],d[AO]); couple_home();}
void app_release(float dy,float vy,u32 now){   /* the pointerup rules for state 'app' */
  if(cur<0)return; Win*w=&WIN[cur]; float v=-vy*500.f; float W=(float)sw,H=(float)sh;
  int fresh=G.haspr&&(now-G.prt)<90;                                       /* a finger that rested before lifting hands over no speed */
  if(dy<24.f*PS){win_go(w,0.f,0.f,W,H,0.f,100.f);}                         /* barely moved: back to full screen */
  else if(vy>.55f*PS||dy>H*.6f||dy>H*.1f){app_go_home(fresh?G.pv:0,v);}    /* flick or long swipe: home (the app switcher is not there yet, so the middle range goes home too) */
  else{win_go(w,0.f,0.f,W,H,0.f,100.f);w->m.v[AY]=-v;}                     /* a short slow swipe: springs back to full screen with the speed of the finger */
  G.hasd0=0;G.haspr=0;}

/* ================================================================== how a window looks (script.js applyWin(), without the island) */
typedef struct{float x,y,w,h,rad,ic,sz,ax,frac;int opa,c0r,c0g,c0b,a0,stretch,sides;}Look;
static void win_look(const Win*w,Look*L){
  const float*s=w->m.s; float W=(float)sw,H=(float)sh;
  float sc=maxf(s[AW]/W,.001f), ck=clampf(w->B.s[1]/100.f,0.f,1.f);           /* ck: how much of the closing look */
  float pg=(w->closing&&w->grid)?(Ps-w->icP):0.f;                              /* how far the pager has moved since the target icon was measured */
  float p=clampf((s[AW]-w->icw)/(W-w->icw),0.f,1.f);
  float hk=(w->closing&&hmode)?1.f+(app_homeK()-1.f)*(1.f-p)*ck:1.f;           /* the icon it lands on is still zooming: scale the window about the screen centre by the home screen's live zoom */
  L->x=W*.5f*(1.f-hk)+hk*(s[AX]+pg); L->y=H*.5f*(1.f-hk)+hk*s[AY]; L->w=hk*s[AW]; L->h=hk*s[AH];
  /* corner radius follows the size: icon radius while small, the display radius while it moves, square again once fully open */
  float r=lerpf(0.f,minf(.225f*minf(s[AW],s[AH]),APP_DISPLAY_R*PS),clampf((1.f-p)/.08f,0.f,1.f));
  L->rad=r*hk; {float mr=minf(L->w,L->h)*.5f; if(L->rad>mr)L->rad=mr; if(L->rad<0.f)L->rad=0.f;}
  L->opa=(int)(clampf(s[AO],0.f,100.f)*2.56f+.5f);
  /* the artwork: opening it dissolves as the window grows (gone at ~55%, fully there at ~12%); closing it fades in later (from ~25%, full at ~3%) */
  float icO=clampf((ICON_FADE_END-p)/ICON_FADE_LEN,0.f,1.f), icC=clampf((.25f-p)/.22f,0.f,1.f), ic=lerpf(icO,icC,ck);
  /* closing: the white backing goes transparent and the app fades out as the icon fades in, so the icon never blends over white */
  float bgA=1.f-ck, frA=lerpf(1.f,(1.f-icC)*(1.f-icC)*sqrtf_(clampf((p-.02f)/.3f,0.f,1.f)),ck);
  u32 bgc=appfw_has(w->id)?appfw_bg(w->id):APP_BG; float fr_r=(float)(bgc>>16&255),fr_g=(float)(bgc>>8&255),fr_b=(float)(bgc&255);
  float ca=frA+bgA*(1.f-frA);
  L->c0r=(int)(fr_r*frA+255.f*bgA*(1.f-frA)+.5f); L->c0g=(int)(fr_g*frA+255.f*bgA*(1.f-frA)+.5f); L->c0b=(int)(fr_b*frA+255.f*bgA*(1.f-frA)+.5f);
  L->a0=(int)(ca*255.f+.5f); if(L->c0r>255)L->c0r=255; if(L->c0g>255)L->c0g=255; if(L->c0b>255)L->c0b=255;
  /* the artwork stays square at the top; its bottom edge (a thin slice) is stretched down to fill the rest of the window.
     (h < w, a moment while closing: its left and right edge columns are stretched out to the window's sides the same way) */
  float f=sc*hk, sz=minf(L->w,L->h), szu=sz/f; if(szu<1.f)szu=1.f;           /* szu: the artwork's size in unscaled px */
  float b=maxf(szu*.02f,.5f*PS); L->frac=b/szu; if(L->frac>1.f)L->frac=1.f;
  float gu=(s[AH]-minf(s[AW],s[AH]))/sc, glu=(W-minf(s[AW],s[AH])/sc)*.5f;
  L->ic=ic; L->sz=sz; L->ax=(L->w-sz)*.5f;
  L->stretch=ic>.002f&&gu>.5f*PS; L->sides=ic>.002f&&glu>.5f*PS;}

int app_covers(void){   /* a fully opaque square window over the whole screen: the wallpaper and the home screen behind it need not be drawn */
  for(int i=0;i<ICON_N&&i<40;i++)if(WIN[i].vis){
    Look L; win_look(&WIN[i],&L);
    if(L.x<=.5f&&L.y<=.5f&&L.x+L.w>=sw-.5f&&L.y+L.h>=sh-.5f&&L.rad<=.5f&&L.opa>=256&&L.a0>=255)return 1;}
  return 0;}

/* ---- sampling the artwork (a plain 128x128 square, no rounded corners) */
static u32 art_at(const u32*A,float u,float v,float su,float sv){   /* u,v: 0..1 across the artwork. su,sv: artwork pixels per output pixel */
  float fx=u*IPX,fy=v*IPX;
  if(su<=1.f&&sv<=1.f){   /* enlarging: bilinear */
    float sx=fx-.5f,sy=fy-.5f; int i0=ifloor(sx),j0=ifloor(sy),wx=(int)((sx-i0)*256.f),wy=(int)((sy-j0)*256.f);
    int i1=clampi(i0+1,0,IPX-1),j1=clampi(j0+1,0,IPX-1); i0=clampi(i0,0,IPX-1); j0=clampi(j0,0,IPX-1);
    u32 p00=A[j0*IPX+i0],p01=A[j0*IPX+i1],p10=A[j1*IPX+i0],p11=A[j1*IPX+i1],o=0;
    for(int sh_=0;sh_<=16;sh_+=8){int a=(int)(p00>>sh_&255),b=(int)(p01>>sh_&255),c=(int)(p10>>sh_&255),d=(int)(p11>>sh_&255);
      int t0=a+(((b-a)*wx)>>8),t1=c+(((d-c)*wx)>>8); o|=(u32)(t0+(((t1-t0)*wy)>>8))<<sh_;}
    return o;}
  int nx=su>1.f?4:1,ny=sv>1.f?4:1,r=0,g=0,b=0;   /* shrinking: 4 x 4 samples across the pixel, like ico_finish() makes the icon at layout size */
  for(int j=0;j<ny;j++){int sy=clampi((int)(fy-sv*.5f+(j+.5f)/ny*sv),0,IPX-1);
    for(int q=0;q<nx;q++){int sx=clampi((int)(fx-su*.5f+(q+.5f)/nx*su),0,IPX-1); u32 p=A[sy*IPX+sx]; r+=p>>16&255;g+=p>>8&255;b+=p&255;}}
  int n=nx*ny; return (u32)(r/n)<<16|(u32)(g/n)<<8|(u32)(b/n);}

/* ---- one window: rounded rectangle (anti-aliased), background + app colour, the artwork on top, all composited into bb */
static void win_raster(const Look*L,const u32*art){
  float X=L->x,Y=L->y,Wd=L->w,Ht=L->h,rad=L->rad,cx=X+Wd*.5f,cy=Y+Ht*.5f,hw=Wd*.5f,hh=Ht*.5f;
  int x0=maxi(0,ifloor(X)),x1=mini(sw,ifloor(X+Wd)+1),y0=maxi(0,ifloor(Y)),y1=mini(sh,ifloor(Y+Ht)+1);
  if(x1<=x0||y1<=y0||L->opa<=0)return;
  int opa=L->opa>256?256:L->opa, ia=(int)(L->ic*256.f+.5f); if(ia>256)ia=256;
  int useart=art&&L->ic>.002f; float sz=L->sz<1.f?1.f:L->sz,ax=L->ax,fr=L->frac,g=Ht-sz;
  u32 c0=(u32)L->c0r<<16|(u32)L->c0g<<8|(u32)L->c0b; int a0=L->a0;
  int xin0=ifloor(X+rad+1.f)+1,xin1=ifloor(X+Wd-rad-1.f);   /* on a straight row the middle of the window is fully covered */
  for(int y=y0;y<y1;y++){
    float py=y+.5f,ly=py-Y; u32*d=&bb[(SY+y)*SW+SX];
    int band=ly>=rad+1.f&&Ht-ly>=rad+1.f, rowart=useart&&(ly<sz||L->stretch);
    for(int x=x0;x<x1;){
      if(band&&!rowart&&a0>=255&&opa>=256&&x>=xin0&&x<xin1){int e=mini(xin1,x1); for(;x<e;x++)d[x]=c0; continue;}   /* the plain middle of the window */
      int cv; float px=x+.5f,lx=px-X;
      if(band&&x>=xin0&&x<xin1)cv=255;
      else{float mn=minf(minf(lx,Wd-lx),minf(ly,Ht-ly));
        if(mn>=rad)cv=mn>=.5f?255:(int)((.5f+mn)*255.f); else cv=cov(sd_rr(px,py,cx,cy,hw,hh,rad));}
      if(cv<=0){x++;continue;}
      cv=(cv*opa)>>8;
      int cr=L->c0r,cg=L->c0g,cb=L->c0b,ca=a0;
      if(rowart){
        float u=0,v=0,su=0,sv=0; int hit=0;
        if(ly<sz){v=ly/sz;sv=(float)IPX/sz;
          if(lx>=ax&&lx<ax+sz){u=(lx-ax)/sz;su=(float)IPX/sz;hit=1;}
          else if(L->sides&&lx<ax&&ax>0.f){u=fr*(lx/ax);su=fr*(float)IPX/ax;hit=1;}                    /* left edge column, stretched out */
          else if(L->sides&&lx>=ax+sz&&ax>0.f){u=1.f-fr+fr*((lx-ax-sz)/ax);su=fr*(float)IPX/ax;hit=1;}   /* right edge column */
        }else if(L->stretch&&g>0.f&&lx>=ax&&lx<ax+sz){u=(lx-ax)/sz;su=(float)IPX/sz;v=1.f-fr+fr*((ly-sz)/g);sv=fr*(float)IPX/g;hit=1;}   /* the bottom slice, stretched down */
        if(hit){u32 q=art_at(art,u,v,su,sv); int qr=(int)(q>>16&255),qg=(int)(q>>8&255),qb=(int)(q&255);
          cr=(qr*ia+cr*(256-ia))>>8; cg=(qg*ia+cg*(256-ia))>>8; cb=(qb*ia+cb*(256-ia))>>8; ca=(255*ia+ca*(256-ia))>>8;}}
      if(cv>=255&&ca>=255){d[x]=(u32)cr<<16|(u32)cg<<8|(u32)cb; x++; continue;}
      {int ea=(ca*cv+127)/255; u32 dv=d[x];
       int r=(cr*cv+127)/255+((int)(dv>>16&255)*(255-ea)+127)/255, gg=(cg*cv+127)/255+((int)(dv>>8&255)*(255-ea)+127)/255, b=(cb*cv+127)/255+((int)(dv&255)*(255-ea)+127)/255;
       if(r>255)r=255; if(gg>255)gg=255; if(b>255)b=255; d[x]=(u32)r<<16|(u32)gg<<8|(u32)b;}
      x++;}}}

static void win_content(const Win*w,const Look*L){
  const Layer*A=appfw_layer(w->id); if(!A)return;
  float p=win_p(w); int op=(int)(clampf((p-.45f)/.4f,0.f,1.f)*256.f); op=op*L->opa>>8; if(op<=0)return;
  if(L->x<=.5f&&L->y<=.5f&&L->w>=sw-.5f&&L->h>=sh-.5f)comp(A,0,op);   /* full screen: no scaling */
  else{TD=bb;TS=SW;TOX=SX;TOY=SY;TWd=sw;THt=sh;Topq=1; tex_draw(A->px,A->w,A->h,L->x,L->y,L->w,L->h,op,0);}}
void app_draw(void){   /* every window that is on screen, oldest first */
  sync_status();
  int ord[40],n=0;
  for(int i=0;i<ICON_N&&i<40;i++)if(WIN[i].vis){int k=n++; while(k>0&&WIN[ord[k-1]].z>WIN[i].z){ord[k]=ord[k-1];k--;} ord[k]=i;}
  for(int k=0;k<n;k++){Look L; win_look(&WIN[ord[k]],&L); win_raster(&L,IC[ord[k]].art); win_content(&WIN[ord[k]],&L);}}
