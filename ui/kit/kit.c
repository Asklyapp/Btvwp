/* Blueberry OS - UI kit: the shared look (colours, text helpers, glyphs, list parts, keypad keys, the floating bar) */
#include "gfx.h"
#include "text.h"
#include "kit.h"

/* ================================================================== clipping */
static int cy0=0,cy1=1<<20;
static void plot_clip(int x,int y,u32 c,int a){if(y<cy0||y>=cy1)return; plot_lay(x,y,c,a);}
void kit_clip(int y0,int y1){cy0=y0;cy1=y1;PLOT=plot_clip;}
void kit_unclip(void){PLOT=plot_lay;}

/* ================================================================== text */
float kit_text_w(int f,float size,const char*s){return tw(f,size,s,0.f);}
void kit_text(int f,float size,float x,float cy,const char*s,u32 c,int a){txt(f,size,x,cy+size*.36f,s,c,a,0.f);}
void kit_text_r(int f,float size,float x,float cy,const char*s,u32 c,int a){kit_text(f,size,x-tw(f,size,s,0.f),cy,s,c,a);}
void kit_text_c(int f,float size,float x,float cy,const char*s,u32 c,int a){kit_text(f,size,x-tw(f,size,s,0.f)*.5f,cy,s,c,a);}
void kit_title(float cy,const char*s){float fs=8.7f*U; txt(1,fs,5.4f*U,cy+fs*.36f,s,KIT_LABEL,255,-.02f*fs);}

/* ================================================================== glyphs: "inside" tests in a 24 x 24 box (same idea as the status bar icons) */
static float dseg(float x,float y,float x0,float y0,float x1,float y1){
  float dx=x1-x0,dy=y1-y0,t=((x-x0)*dx+(y-y0)*dy)/(dx*dx+dy*dy); t=t<0?0:t>1?1:t;
  float px=x0+t*dx-x,py=y0+t*dy-y; return sqrtf_(px*px+py*py);}
static float dist(float x,float y,float cx,float cy){float dx=x-cx,dy=y-cy;return sqrtf_(dx*dx+dy*dy);}
static const float STAR[]={12,2.2f, 14.59f,9.24f, 22.08f,9.52f, 16.19f,14.16f, 18.23f,21.38f, 12,17.2f, 5.77f,21.38f, 7.81f,14.16f, 1.92f,9.52f, 9.41f,9.24f};
static int in_star(float x,float y){return pip(STAR,10,x,y);}
static int in_clock(float x,float y){
  if(fabs_(dist(x,y,12,12)-9.4f)<=1.1f)return 1;
  if(fabs_(x-12)<=.95f&&y>=6.3f&&y<=12.95f)return 1;
  return fabs_(y-12)<=.95f&&x>=11.05f&&x<=16.5f;}
static int in_person(float x,float y){
  if(dist(x,y,12,7.2f)<=4.6f)return 1;
  if(y>22.f)return 0; float a=(x-12)/9.f,b=(y-22)/8.2f; return a*a+b*b<=1.f;}
static int in_keypad(float x,float y){
  static const float C[3]={4.5f,12.f,19.5f};
  for(int j=0;j<3;j++)for(int i=0;i<3;i++)if(dist(x,y,C[i],C[j])<=2.4f)return 1; return 0;}
static int in_search(float x,float y){return fabs_(dist(x,y,10,10)-6.2f)<=1.15f||dseg(x,y,14.8f,14.8f,20.8f,20.8f)<=1.25f;}
static int in_phone(float x,float y){   /* a handset: a thick arc with an earpiece and a mouthpiece at its ends */
  float r=dist(x,y,15.5f,8.5f);
  if(r>=6.4f&&r<=10.6f){float dx=x-15.5f,dy=y-8.5f; if(dx<=.35f*(-dy)+0.f&&dy>=-1.f&&dx<=1.f)return 1;}   /* the lower-left quarter of the ring */
  return dist(x,y,6.6f,7.4f)<=3.3f||dist(x,y,16.6f,17.4f)<=3.3f;}
static const float BKS[]={2,12, 8.2f,4.8f, 21.5f,4.8f, 21.5f,19.2f, 8.2f,19.2f};
static int in_back_body(float x,float y){return pip(BKS,5,x,y);}
static int in_back_x(float x,float y){return dseg(x,y,11.4f,9.4f,16.8f,14.6f)<=1.05f||dseg(x,y,16.8f,9.4f,11.4f,14.6f)<=1.05f;}
static int in_info_ring(float x,float y){return fabs_(dist(x,y,12,12)-10.2f)<=1.05f;}
static int in_info_i(float x,float y){return dist(x,y,12,7.6f)<=1.35f||(x>=10.9f&&x<=13.1f&&y>=10.6f&&y<=17.6f);}

void kit_glyph(int g,float cx,float cy,float size,u32 c,int a){
  float s=size/24.f,ox=cx-size*.5f,oy=cy-size*.5f;
  switch(g){
    case KIT_STAR:sshape(in_star,ox,oy,s,24,24,c,a);break;
    case KIT_CLOCK:sshape(in_clock,ox,oy,s,24,24,c,a);break;
    case KIT_PERSON:sshape(in_person,ox,oy,s,24,24,c,a);break;
    case KIT_KEYPAD:sshape(in_keypad,ox,oy,s,24,24,c,a);break;
    case KIT_SEARCH:sshape(in_search,ox,oy,s,24,24,c,a);break;
    case KIT_PHONE:sshape(in_phone,ox,oy,s,24,24,c,a);break;
    case KIT_BACKSPACE:sshape(in_back_body,ox,oy,s,24,24,c,a); sshape(in_back_x,ox,oy,s,24,24,0xffffff,a);break;
    case KIT_INFO:sshape(in_info_ring,ox,oy,s,24,24,c,a); sshape(in_info_i,ox,oy,s,24,24,c,a);break;}}

/* ================================================================== parts */
void kit_shadow(float x,float y,float w,float h,float r,int strength){   /* soft shadow: a few growing, faint copies */
  for(int i=6;i>=1;i--){float g=i*.55f*U; rr(x-g,y-g+1.1f*U,w+2*g,h+2*g,r+g,0x000000,strength/7);}}
void kit_hairline(float x0,float x1,float y){rr(x0,y,x1-x0,(PS>1.f?PS:1.f)*.8f,0.f,KIT_LINE,255);}
void kit_avatar(float cx,float cy,float r,const char*name){
  char in[3]; int n=0; const char*p=name; if(*p)in[n++]=*p;
  for(;*p;p++)if(*p==' '&&p[1]&&n<2){in[n++]=p[1];break;} in[n]=0;
  circ(cx,cy,r,0xA9A9AF,255); kit_text_c(0,r*.95f,cx,cy,in,0xffffff,255);}
void kit_search_field(float x,float y,float w,float h,const char*placeholder){
  rr(x,y,w,h,h*.3f,KIT_FILL,255);
  kit_glyph(KIT_SEARCH,x+h*.62f,y+h*.5f,h*.5f,KIT_LABEL2,255);
  kit_text(0,h*.46f,x+h*1.02f,y+h*.5f,placeholder,KIT_LABEL2,255);}
void kit_segmented(float x,float y,float w,float h,const char*const*labels,int n,int sel){
  rr(x,y,w,h,h*.3f,KIT_FILL,255);
  float sw_=w/n,pad=h*.09f;
  rr(x+sel*sw_+pad,y+pad,sw_-2*pad,h-2*pad,(h-2*pad)*.3f,0xffffff,255);
  for(int i=0;i<n;i++)kit_text_c(0,h*.46f,x+(i+.5f)*sw_,y+h*.5f,labels[i],KIT_LABEL,255);}
int kit_segmented_hit(float x,float y,float w,float h,int n,float tx,float ty){
  if(tx<x||tx>=x+w||ty<y||ty>=y+h)return -1; int i=(int)((tx-x)/(w/n)); return i<0?0:i>=n?n-1:i;}
void kit_round_key(float cx,float cy,float r,const char*big,const char*small,int pressed){
  circ(cx,cy,r,pressed?0xCDCDD2:KIT_FILL,255);
  float bs=r*.86f;
  if(small&&*small){kit_text_c(0,bs,cx,cy-r*.12f,big,KIT_LABEL,255); kit_text_c(1,r*.22f,cx,cy+r*.52f,small,KIT_LABEL,255);}
  else kit_text_c(0,bs,cx,cy+(big[0]=='*'?r*.16f:0.f),big,KIT_LABEL,255);}
void kit_round_button(float cx,float cy,float r,u32 colour,int glyph){circ(cx,cy,r,colour,255); kit_glyph(glyph,cx,cy,r*1.05f,0xffffff,255);}

/* ================================================================== the floating navigation bar */
static void bar_rect(float*x,float*y,float*w,float*h){*x=4.f*U;*w=sw-8.f*U;*h=15.6f*U;*y=sh-10.8f*U-*h;}   /* floats 10.8u above the bottom: clear of the swipe-up strip */
float kit_bar_top(void){float x,y,w,h;bar_rect(&x,&y,&w,&h);return y;}
void kit_bar_draw(const KitTab*t,int n,int sel){
  float bx,by,bw,bh; bar_rect(&bx,&by,&bw,&bh);
  kit_shadow(bx,by,bw,bh,bh*.5f,92);
  rr(bx-.5f*PS,by-.5f*PS,bw+PS,bh+PS,bh*.5f+.5f*PS,0xDADADF,255);          /* hairline edge */
  rr(bx,by,bw,bh,bh*.5f,0xF7F7F9,255);                                    /* fill */
  float pad=1.2f*U,iw=(bw-2*pad)/n;
  for(int i=0;i<n;i++){
    float x0=bx+pad+i*iw,cx=x0+iw*.5f; u32 col=i==sel?KIT_BLUE:0x5E5E64;
    if(i==sel)rr(x0+.4f*U,by+pad,iw-.8f*U,bh-2*pad,(bh-2*pad)*.5f,0xE4E4EA,255);   /* the selected capsule */
    kit_glyph(t[i].glyph,cx,by+bh*.36f,5.9f*U,col,255);
    kit_text_c(0,2.35f*U,cx,by+bh*.77f,t[i].label,col,255);}}
int kit_bar_hit(int n,float tx,float ty){
  float bx,by,bw,bh; bar_rect(&bx,&by,&bw,&bh);
  if(tx<bx||tx>=bx+bw||ty<by||ty>=by+bh)return -1;
  float pad=1.2f*U,iw=(bw-2*pad)/n; int i=(int)((tx-bx-pad)/iw); return i<0?0:i>=n?n-1:i;}
