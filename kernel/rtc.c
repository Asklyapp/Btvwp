/* Blueberry OS - real time clock (CMOS) */
#include "types.h"
#include "io.h"
#include "config.h"
#include "rtc.h"
#include "timer.h"
#ifdef BB_J4
/* the J4 has no RTC driver yet: the clock starts at BB_EPOCH (2026-12-06 12:00:00 UTC) and counts up from power-on */
#define BB_EPOCH 1796558400LL
#define RTC_SECONDS ((long long)BB_EPOCH+(long long)(now_ms()/1000))
#else
#define RTC_SECONDS ((long long)*(volatile u32*)0x09010000UL)
#endif

#if defined(__aarch64__) || defined(BB_J4)
/* PL031 real time clock of the QEMU "virt" machine: one register, seconds since 1970 (UTC) */
void rtc(struct tm*t){
  long long s=RTC_SECONDS+(long long)ARM_TZ_MIN*60;
  if(s<0)s=0;
  long days=(long)(s/86400),rem=(long)(s%86400);
  long z=days+719468,era=z/146097,doe=z-era*146097,yoe=(doe-doe/1460+doe/36524-doe/146096)/365,y=yoe+era*400,doy=doe-(365*yoe+yoe/4-yoe/100),mp=(5*doy+2)/153;
  long d=doy-(153*mp+2)/5+1,m=mp<10?mp+3:mp-9; if(m<=2)y++;
  t->h=(int)(rem/3600);t->m=(int)(rem%3600/60);t->s=(int)(rem%60);t->d=(int)d;t->mo=(int)m;t->y=(int)y;}
#else
static u8 cmos(u8 r){outb(0x70,r);return inb(0x71);}
void rtc(struct tm*t){
  int guard=100000; while((cmos(0x0A)&0x80)&&guard--);
  u8 s=cmos(0),m=cmos(2),h=cmos(4),d=cmos(7),mo=cmos(8),y=cmos(9),b=cmos(0x0B);
  int pm=(h&0x80)!=0; h&=0x7f;
  if(!(b&4)){
#define BCD(v) ((v&15)+(v>>4)*10)
    s=BCD(s);m=BCD(m);h=BCD(h);d=BCD(d);mo=BCD(mo);y=BCD(y);}
  if(!(b&2)){ if(pm&&h<12)h+=12; if(!pm&&h==12)h=0; }
  t->h=h;t->m=m;t->s=s;t->d=d?d:1;t->mo=(mo>=1&&mo<=12)?mo:1;t->y=2000+y;}
#endif
const char*MON[]={"","January","February","March","April","May","June","July","August","September","October","November","December"};
const char*DAY[]={"Saturday","Sunday","Monday","Tuesday","Wednesday","Thursday","Friday"};
int wday(int d,int m,int y){if(m<3){m+=12;y--;}int k=y%100,j=y/100;return(d+13*(m+1)/5+k+k/4+j/4+5*j)%7;}
