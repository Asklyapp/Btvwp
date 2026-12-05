/* Host-side render test (runs on a PC, not in the OS): draws a fixed series of screens through the real
   modules and prints a checksum of the pixels after each one. tests/run.sh compares them with tests/golden_*.txt.
   After an intentional visual change run:  tests/run.sh --update */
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
/* Renders a fixed series of screens and prints a checksum of the pixels after each one.
   The same body is compiled against the OLD single-file kernel and the NEW split modules; the output must match. */
static struct bootinfo fakebi;
static unsigned hsh(const unsigned*p,long n){unsigned h=2166136261u;for(long i=0;i<n;i++){h^=p[i];h*=16777619u;}return h;}
static void dump(const char*tag){printf("%-22s bb=%08x\n",tag,hsh((const unsigned*)bb,(long)SW*SH));}
static void dumpfb(const char*tag){printf("%-22s fb=%08x\n",tag,hsh((const unsigned*)0x20000000,(long)SW*SH));}
int usb_poll(void){return 0;} void usb_init(void){} int usb_events;
int main(int argc,char**argv){
  int W=argc>1?atoi(argv[1]):1024,H=argc>2?atoi(argv[2]):768;
  if(mmap((void*)0x400000,192u<<20,PROT_READ|PROT_WRITE,MAP_FIXED|MAP_ANONYMOUS|MAP_PRIVATE,-1,0)==MAP_FAILED){perror("mmap");return 1;}
  if(mmap((void*)0x20000000,(size_t)W*H*4,PROT_READ|PROT_WRITE,MAP_FIXED|MAP_ANONYMOUS|MAP_PRIVATE,-1,0)==MAP_FAILED){perror("mmap fb");return 1;}
  fakebi.fb=0x20000000; fakebi.pitch=W*4; fakebi.w=W; fakebi.h=H; fakebi.bpp=32; fakebi.rpos=16; fakebi.gpos=8; fakebi.bpos=0;
  struct bootinfo*info=&fakebi;
  bi=info; SW=bi->w; SH=bi->h; bb=(u32*)0x400000;
  PH=SH; sh=PH; sw=sh*9/19; PW=sw; PX=(SW-PW)/2; PY=(SH-PH)/2; SX=PX; SY=PY;
  U=sw/100.f; PS=U/3.9f;
  heap_init((BB_ADDR+SW*SH*4+4095)&~4095u);
  timer_init();
  boot_screen_init();
  boot_draw(); blit(0,0,SW,SH);
  dump("boot screen"); dumpfb("boot screen (video)");
  rtc(&T);
  wall_init();
  int sth=(int)(14.f*U)+2; layer_make(&LOCK,sw,sh); layer_make(&STI,sw,sth); layer_make(&STT,sw,sth); layer_make(&FPSL,sw,(int)(6.f*U)+2);
  lock_build(); status_build(); clock_build(); home_init();
  /* locked */
  locked=1; lockvis=1; lockingDown=0; Ly=0; scene_draw(); dump("locked");
  /* swipe up in progress */
  Ly=-sh*.35f; scene_draw(); dump("lock dragged 35%");
  Ly=-sh*.9f; scene_draw(); dump("lock dragged 90%");
  /* unlocked, fly-in */
  locked=0; lockvis=0; Ly=-(float)sh; entering=1; entP=0; ent_t0=0;
  NOW=40000; scene_draw(); dump("fly-in 0.04s");
  NOW=100000; scene_draw(); dump("fly-in 0.10s");
  NOW=300000; scene_draw(); dump("fly-in 0.30s");
  NOW=600000; scene_draw(); dump("fly-in 0.60s");
  entering=0; scene_draw(); dump("home idle");
  Ps=-sw*.4f; scene_draw(); dump("pager 40%");
  Ps=-(float)sw; scene_draw(); dump("pager page 2");
  Ps=0;
  clock_icon_update(500); scene_draw(); dump("clock icon +0.5s");
  /* lock down transition */
  lock_now();
  Ly=-sh*.95f; scene_draw(); dump("lock down 5%");
  Ly=-sh*.6f; scene_draw(); dump("lock down 40%");
  Ly=-sh*.2f; scene_draw(); dump("lock down 80%");
  lockingDown=0; Ly=0; scene_draw(); dump("locked again");
  /* fps / usb overlay */
  fps_v=118; cost_us=4321; scene_draw(); dump("fps overlay");
  /* pointer dot + present */
  mx=SX+sw/3; my=SY+sh/2; mb=0; touch_only=0; present(); dumpfb("present + pointer");
  mb=1; present(); dumpfb("present + pressed");
  present_rect(10,10,60,60); dumpfb("present_rect");
  /* app windows: open from an icon, swipe-drag, close (fixed 1/120 s steps: deterministic) */
  locked=0; lockvis=0; lockingDown=0; Ly=-(float)sh; entering=0; Ps=Pt=0; app_init();
  app_launch(5); dump("app launch");
  for(int i=0;i<12;i++)app_step(1.f/120.f); dump("app open 0.1s");
  for(int i=0;i<24;i++)app_step(1.f/120.f); dump("app open 0.3s");
  for(int i=0;i<240;i++)app_step(1.f/120.f); dump("app open rest");
  app_drag_begin(); app_drag(30.f,150.f,1000); dump("app drag"); app_release(150.f,.7f*PS,1010);
  for(int i=0;i<18;i++)app_step(1.f/120.f); dump("app closing 0.15s");
  for(int i=0;i<600;i++)app_step(1.f/120.f); dump("app closed");
  return 0;
}
