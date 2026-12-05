/* Host-side frame dump of the app open / close animation (not part of run.sh): writes PPM frames of the phone screen.
   usage: app_frames W H icon outdir   (frames at fixed times, driven with fixed time steps: deterministic) */
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#define memset k_memset
#define memcpy k_memcpy
#include "gfx.h"
#include "text.h"
#include "ui.h"
#include "timer.h"
#include "rtc.h"
#include "pointer.h"
#include "usb.h"
void *k_memset(void*d,int c,unsigned n){unsigned char*p=d;while(n--)*p++=(unsigned char)c;return d;}
void *k_memcpy(void*d,const void*s,unsigned n){unsigned char*a=d;const unsigned char*b=s;while(n--)*a++=*b++;return d;}
static struct bootinfo fakebi;
int usb_poll(void){return 0;} void usb_init(void){} int usb_events;
static const char*dir; static int fno=0;
static void shot(const char*tag){
  scene_draw(); char fn[256]; snprintf(fn,sizeof fn,"%s/%02d_%s.ppm",dir,fno++,tag); FILE*f=fopen(fn,"wb"); fprintf(f,"P6\n%d %d\n255\n",sw,sh);
  for(int y=0;y<sh;y++)for(int x=0;x<sw;x++){u32 p=bb[(SY+y)*SW+SX+x];fputc(p>>16&255,f);fputc(p>>8&255,f);fputc(p&255,f);} fclose(f);}
static void run_to(float t,float*now,const char*tag){   /* advance to time t (seconds since T0) in 1/120 s steps, then take a shot */
  while(*now+1e-6f<t){app_step(1.f/120.f);*now+=1.f/120.f;} char b[64]; snprintf(b,sizeof b,"%s_%03d",tag,(int)(t*1000+.5f)); shot(b);}
int main(int argc,char**argv){
  int W=atoi(argv[1]),H=atoi(argv[2]),icon=atoi(argv[3]); dir=argv[4]; int mode=argc>5?atoi(argv[5]):0;
  mmap((void*)0x400000,192u<<20,PROT_READ|PROT_WRITE,MAP_FIXED|MAP_ANONYMOUS|MAP_PRIVATE,-1,0);
  mmap((void*)0x20000000,(size_t)W*H*4,PROT_READ|PROT_WRITE,MAP_FIXED|MAP_ANONYMOUS|MAP_PRIVATE,-1,0);
  fakebi.fb=0x20000000; fakebi.pitch=W*4; fakebi.w=W; fakebi.h=H; fakebi.bpp=32; fakebi.rpos=16; fakebi.gpos=8; fakebi.bpos=0;
  bi=&fakebi; SW=W; SH=H; bb=(u32*)0x400000; PH=SH; sh=PH; sw=sh*9/19; PW=sw; PX=(SW-PW)/2; PY=(SH-PH)/2; SX=PX; SY=PY; U=sw/100.f; PS=U/3.9f;
  heap_init((BB_ADDR+SW*SH*4+4095)&~4095u); timer_init(); boot_screen_init(); rtc(&T); wall_init();
  int sth=(int)(14.f*U)+2; layer_make(&LOCK,sw,sth*0+sh); layer_make(&STI,sw,sth); layer_make(&STT,sw,sth); layer_make(&FPSL,sw,(int)(6.f*U)+2);
  lock_build(); status_build(); clock_build(); home_init(); app_init();
  locked=0; lockvis=0; lockingDown=0; Ly=-(float)sh; entering=0; Ps=Pt=0;
  shot("home");
  float now=0;
  app_launch(icon); shot("t000");
  if(mode==0){ float ts[]={.02f,.04f,.06f,.08f,.10f,.13f,.16f,.20f,.25f,.30f,.40f,.60f,1.0f};
    for(int i=0;i<13;i++)run_to(ts[i],&now,"open");
    app_go_home(0,0); float t0=now; float cs[]={.02f,.04f,.06f,.08f,.10f,.13f,.16f,.20f,.25f,.30f,.40f,.60f,1.2f};
    for(int i=0;i<13;i++)run_to(t0+cs[i],&now,"close");
    run_to(t0+6.0f,&now,"close");
  } else {  /* swipe-up drag: finger moves up from the bottom strip, then releases */
    run_to(1.0f,&now,"open");
    app_drag_begin(); u32 ms=1000; float dys[]={20,60,120,200,260,300};
    for(int i=0;i<6;i++){ms+=16; app_drag(dys[i]*.15f,dys[i]*PS/ (390.f/sw*PS) *0+dys[i]*(sh/844.f),ms); shot("drag");}
    app_release(300*(sh/844.f),1.0f*PS,ms+8);
    float t0=now; float cs[]={.03f,.06f,.10f,.15f,.20f,.30f,.45f,.7f,1.2f};
    for(int i=0;i<9;i++)run_to(t0+cs[i],&now,"close");
  }
  return 0;}
