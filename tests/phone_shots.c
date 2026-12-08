/* Host-side screenshots of the Phone app (not part of run.sh): opens it, taps through the tabs, scrolls, types on the keypad.
   usage: phone_shots W H outdir   (writes PPM files; convert them on a PC with any image tool) */
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#define memset k_memset
#define memcpy k_memcpy
#include "gfx.h"
#include "text.h"
#include "ui.h"
#include "appfw.h"
#include "kit.h"
#include "timer.h"
#include "rtc.h"
#include "pointer.h"
#include "usb.h"
void *k_memset(void*d,int c,unsigned n){unsigned char*p=d;while(n--)*p++=(unsigned char)c;return d;}
void *k_memcpy(void*d,const void*s,unsigned n){unsigned char*a=d;const unsigned char*b=s;while(n--)*a++=*b++;return d;}
static struct bootinfo fakebi; int usb_poll(void){return 0;} void usb_init(void){} int usb_events;
static const char*dir; static int fno=0;
static void shot(const char*tag){
  scene_draw(); char fn[256]; snprintf(fn,sizeof fn,"%s/%02d_%s.ppm",dir,fno++,tag); FILE*f=fopen(fn,"wb"); fprintf(f,"P6\n%d %d\n255\n",sw,sh);
  for(int y=0;y<sh;y++)for(int x=0;x<sw;x++){u32 p=bb[(SY+y)*SW+SX+x];fputc(p>>16&255,f);fputc(p>>8&255,f);fputc(p&255,f);} fclose(f);}
static void settle(float t){for(float n=0;n<t;n+=1.f/120.f)app_step(1.f/120.f);}
static void tap(float x,float y){app_touch(APP_TOUCH_DOWN,x,y); app_touch(APP_TOUCH_UP,x,y);}
static void swipe(float x,float y0,float y1){app_touch(APP_TOUCH_DOWN,x,y0); for(int i=1;i<=8;i++)app_touch(APP_TOUCH_MOVE,x,y0+(y1-y0)*i/8); app_touch(APP_TOUCH_UP,x,y1);}
int main(int argc,char**argv){
  int W=atoi(argv[1]),H=atoi(argv[2]); dir=argv[3];
  mmap((void*)0x400000,192u<<20,PROT_READ|PROT_WRITE,MAP_FIXED|MAP_ANONYMOUS|MAP_PRIVATE,-1,0);
  mmap((void*)0x20000000,(size_t)W*H*4,PROT_READ|PROT_WRITE,MAP_FIXED|MAP_ANONYMOUS|MAP_PRIVATE,-1,0);
  fakebi.fb=0x20000000; fakebi.pitch=W*4; fakebi.w=W; fakebi.h=H; fakebi.bpp=32; fakebi.rpos=16; fakebi.gpos=8; fakebi.bpos=0;
  bi=&fakebi; SW=W; SH=H; bb=(u32*)0x400000; PH=SH; sh=PH; sw=sh*9/19; PW=sw; PX=(SW-PW)/2; PY=(SH-PH)/2; SX=PX; SY=PY; U=sw/100.f; PS=U/3.9f;
  heap_init((BB_ADDR+SW*SH*4+4095)&~4095u); timer_init(); boot_screen_init(); rtc(&T); wall_init();
  int sth=(int)(14.f*U)+2; layer_make(&LOCK,sw,sh); layer_make(&STI,sw,sth); layer_make(&STT,sw,sth); layer_make(&FPSL,sw,(int)(6.f*U)+2);
  lock_build(); status_build(); clock_build(); home_init(); app_init();
  locked=0; lockvis=0; lockingDown=0; Ly=-(float)sh; entering=0; Ps=Pt=0;
  shot("home");
  app_launch(25); settle(.1f); shot("opening"); settle(1.5f); shot("favorites");
  float by=kit_bar_top()+7.f*U, bx=4.f*U+1.2f*U, iw=(sw-8.f*U-2.4f*U)/4;
  tap(bx+iw*1.5f,by); shot("recents");
  tap(sw*.5f+10.f*U,16.3f*U+3.f*U); shot("recents_missed");
  tap(sw*.5f-10.f*U,16.3f*U+3.f*U);
  tap(bx+iw*2.5f,by); shot("contacts");
  swipe(sw*.5f,sh*.7f,sh*.3f); shot("contacts_scrolled");
  tap(bx+iw*3.5f,by); shot("keypad");
  float cx[3]={sw*.5f-24.2f*U,sw*.5f,sw*.5f+24.2f*U};
  tap(cx[0],58.f*U); tap(cx[1],80.2f*U); tap(cx[2],102.4f*U); tap(cx[1],124.6f*U); shot("keypad_typed");
  app_go_home(0,0); settle(.12f); shot("closing"); settle(1.5f); shot("home_again");
  return 0;}
