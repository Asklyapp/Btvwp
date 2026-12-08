/* Phone app - Keypad tab: tap digits to fill the number, backspace removes. The call button does nothing yet. */
#include "gfx.h"
#include "kit.h"
#include "phone.h"

static char num[20]; static int nlen; static int pressed=-1;   /* pressed: 0-11 key, 12 call, 13 backspace */
static const char*const BIG[12]={"1","2","3","4","5","6","7","8","9","*","0","#"};
static const char*const SUB[12]={"","ABC","DEF","GHI","JKL","MNO","PQRS","TUV","WXYZ","","+",""};
#define KR (9.8f*U)
static void key_pos(int i,float*cx,float*cy){
  if(i<12){*cx=sw*.5f+((i%3)-1)*24.2f*U; *cy=(58.f+(i/3)*22.2f)*U;}
  else if(i==12){*cx=sw*.5f;*cy=146.8f*U;}
  else{*cx=sw*.5f+24.2f*U;*cy=146.8f*U;}}
static int hit(float x,float y){
  for(int i=0;i<14;i++){if(i==13&&!nlen)continue; float cx,cy; key_pos(i,&cx,&cy); float dx=x-cx,dy=y-cy; if(dx*dx+dy*dy<=KR*KR)return i;}
  return -1;}
void key_draw(void){
  float fs=8.6f*U,w=kit_text_w(0,fs,num); if(w>80.f*U){fs*=80.f*U/w;}
  if(nlen){kit_text_c(0,fs,sw*.5f,33.f*U,num,KIT_LABEL,255); kit_text_c(0,3.9f*U,sw*.5f,41.5f*U,"Add Number",KIT_BLUE,255);}
  for(int i=0;i<12;i++){float cx,cy; key_pos(i,&cx,&cy); kit_round_key(cx,cy,KR,BIG[i],SUB[i],pressed==i);}
  {float cx,cy; key_pos(12,&cx,&cy); kit_round_button(cx,cy,KR,pressed==12?0x2DB84F:KIT_GREEN,KIT_PHONE);}
  if(nlen){float cx,cy; key_pos(13,&cx,&cy); kit_glyph(KIT_BACKSPACE,cx,cy,6.6f*U,pressed==13?0x6B6B70:0x9A9AA0,255);}}
int key_press(float x,float y,int down){
  int n=down?hit(x,y):-1; if(n==pressed)return 0; pressed=n; return 1;}
int key_tap(float x,float y){
  int k=hit(x,y); if(k<0)return 0;
  if(k<12){if(nlen<16){num[nlen++]=BIG[k][0];num[nlen]=0;} return 1;}
  if(k==13&&nlen){num[--nlen]=0; return 1;}
  return 0;}
