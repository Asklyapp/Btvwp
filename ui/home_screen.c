/* Blueberry OS - home screen */
#include "config.h"
#include "gfx.h"
#include "text.h"
#include "tex.h"
#include "blur.h"
#include "anim.h"
#include "ui.h"
#include "assets.h"
#include "rtc.h"
#include "timer.h"
#include "kstring.h"

/* ================================================================== HOME SCREEN (index.html .home, style.css .pager/.page/.app/.dots/.dock, script.js enterHome / homeTo / page swiping)
   4 columns of 15.4u icons, 8.2u apart, rows start 19u down (row pitch = icon 15.4u + 1.4u + label line + 6.4u), 20 icons a page, then the page dots
   30.2u above the bottom and the dock (95.21u wide, 24.6u high, 2.4u from the bottom). Icons are the 128px artwork from icons.c with the corners rounded here
   (border-radius 22.5%). The clock icon is live: its hands are drawn from the RTC like the web build's <object> icon. */
static const float ENT_DELAY[6]={.067f,0.f,0.f,.067f,.1f,.1f};   /* ENTER.DELAY: seconds of lag per row of icons (rows 2-3 lead) */
Ico IC[40]; static u8 *MASK; int IW,pages; static int DKx,DKy,DKw,DKh,DW,DH,BW,BH;
static u32 *FLAT,*BLURT,*DOCKT,*CLKFACE; static Layer FLATL;
static u8 HIDE[40];   /* icons whose artwork is left out of the flat / blurred copies: the one that an app window is open from (hideIcon) */
float Ps=0,Pt=0,Pv=0; int Pmov=0;                                   /* the pager: position / target / velocity (px) */
int pd=0,pdr=0; float pdx0=0,pdsx=0,pdlx=0,pdv=0; u32 pdlt=0;   /* page drag */
int entering=0,entP=0; u32 ent_t0=0,NOW=0; static struct tm TC; static int clk_last=-1; static u32 clk_s0=0;
/* ---- drawing target: the framebuffer (opaque) or the flat copy of the home screen (premultiplied ARGB). Coordinates are phone-local. */
static void tgt_bb(void){TD=bb;TS=SW;TOX=SX;TOY=SY;TWd=sw;THt=sh;Topq=1;}
static void tgt_flat(void){TD=FLATL.px;TS=sw;TOX=0;TOY=0;TWd=sw;THt=sh;Topq=0;}
/* ---- icons */
static void ico_finish(int i,const u32*rgb){   /* artwork (xRGB) -> rounded, premultiplied hi-res texture, and the layout-size copy (4x4 samples a pixel) */
  u32*hi=IC[i].hi,*lo=IC[i].lo,*art=IC[i].art;
  for(int k=0;k<IPX*IPX;k++)art[k]=0xff000000u|rgb[k];   /* the plain square artwork: the app window pins it to its top */
  for(int k=0;k<IPX*IPX;k++){u32 c=rgb[k];int m=MASK[k]; hi[k]=(u32)m<<24|(u32)((c>>16&255)*m/255)<<16|(u32)((c>>8&255)*m/255)<<8|(u32)((c&255)*m/255);}
  float s=(float)IPX/IW;
  for(int y=0;y<IW;y++)for(int x=0;x<IW;x++){int a=0,r=0,g=0,b=0;
    for(int j=0;j<4;j++){int sy=(int)((y+(j+.5f)*.25f)*s);if(sy>IPX-1)sy=IPX-1;
      for(int q=0;q<4;q++){int sx=(int)((x+(q+.5f)*.25f)*s);if(sx>IPX-1)sx=IPX-1; u32 p=hi[sy*IPX+sx];a+=p>>24;r+=p>>16&255;g+=p>>8&255;b+=p&255;}}
    lo[y*IW+x]=(u32)(a>>4)<<24|(u32)(r>>4)<<16|(u32)(g>>4)<<8|(u32)(b>>4);}
}
static void hand(u32*px,float ang,float v0,float v1,float rad,u32 col){   /* a capsule in the clock SVG's 512 units: v along the hand from the centre, scaled .9 about the centre like the face group */
  float sn=sinf_(ang),cs=cosf_(ang),S=.9f,sc=.25f*S;
  float ax=(256.f+v0*sn*S)*.25f,ay=(256.f-v0*cs*S)*.25f,bx=(256.f+v1*sn*S)*.25f,by=(256.f-v1*cs*S)*.25f,m=rad*sc+1.5f;   /* only the capsule's bounding box */
  int X0=ifloor((ax<bx?ax:bx)-m),X1=ifloor((ax>bx?ax:bx)+m)+1,Y0=ifloor((ay<by?ay:by)-m),Y1=ifloor((ay>by?ay:by)+m)+1;
  X0=clampi(X0,0,IPX);X1=clampi(X1,0,IPX);Y0=clampi(Y0,0,IPX);Y1=clampi(Y1,0,IPX);
  for(int y=Y0;y<Y1;y++)for(int x=X0;x<X1;x++){
    float dx=((x+.5f)*4.f-256.f)/S,dy=((y+.5f)*4.f-256.f)/S, v=dx*sn-dy*cs, w=dx*cs+dy*sn, vc=v<v0?v0:v>v1?v1:v;
    int c=cov((sqrtf_((v-vc)*(v-vc)+w*w)-rad)*sc); if(!c)continue;
    u32 d=px[y*IPX+x]; int ic=255-c;
    px[y*IPX+x]=(((col>>16&255)*c+(d>>16&255)*ic)/255)<<16|(((col>>8&255)*c+(d>>8&255)*ic)/255)<<8|(((col&255)*c+(d&255)*ic)/255);}
}
void clock_icon_update(u32 n){   /* icon.svg: hour / minute hand #1c1c1e, second hand #ff3b30 with a white outline, white dot in the middle */
  static u32 *tmp; if(!tmp)tmp=alloc(IPX*IPX*4); rtc(&TC);
  if(TC.s!=clk_last){clk_last=TC.s;clk_s0=n;}
  float fr=(float)(n-clk_s0)*.001f; if(fr>.999f)fr=.999f;
  float sec=TC.s+fr, mn=TC.m+sec/60.f, hr=(TC.h%12)+mn/60.f, k=3.14159265f/180.f;
  memcpy(tmp,CLKFACE,IPX*IPX*4);
  hand(tmp,hr*30.f*k,1.f,91.f,19.f,0x1c1c1e); hand(tmp,mn*6.f*k,-3.f,149.f,15.f,0x1c1c1e);
  hand(tmp,sec*6.f*k,-48.f,172.f,9.5f,0xffffff); hand(tmp,sec*6.f*k,0.f,0.f,30.f,0xffffff);
  hand(tmp,sec*6.f*k,-48.f,172.f,6.5f,0xff3b30); hand(tmp,sec*6.f*k,0.f,0.f,26.f,0xff3b30);
  hand(tmp,0.f,0.f,0.f,9.f,0xffffff);
  ico_finish(ICON_CLOCK,tmp);
}
static void label_make(Ico*c,const char*name,float cx,float top){   /* .app span: 2.95u, 500, -.1px, max-width 17u with an ellipsis; texture at 1x and 3x (the fly-in scales it up) */
  float fs=2.95f*U,ls=-.1f*PS,maxw=17.f*U; char t[48]; int n=0; while(name[n]&&n<40){t[n]=name[n];n++;} t[n]=0;
  float w=tw(0,fs,t,ls);
  if(w>maxw){for(int m=n-1;m>=1;m--){char u[48];int q;for(q=0;q<m;q++)u[q]=name[q]; u[q++]='.';u[q++]='.';u[q++]='.';u[q]=0; for(q=0;u[q];q++)t[q]=u[q]; t[q]=0; w=tw(0,fs,t,ls); if(w<=maxw)break;}}
  int pad=2; float x0=cx-w*.5f; int tx=ifloor(x0)-pad,ty=ifloor(top)-pad;
  c->lx=tx;c->ly=ty;c->lw=(int)w+2*pad+3;c->lh=(int)(1.211f*fs)+2*pad+3;
  float xin=x0-tx,base=(top-ty)+.969f*fs;
  layer_make(&c->l1,c->lw,c->lh); target_layer(&c->l1); txt(0,fs,xin,base,t,0xffffff,255,ls);
  layer_make(&c->l3,c->lw*3,c->lh*3); target_layer(&c->l3); txt(0,fs*3.f,xin*3.f,base*3.f,t,0xffffff,255,ls*3.f);
}
static void dock_make(void){   /* .dock: rgba(255,255,255,.26) over backdrop-filter blur(30px) saturate(1.6) of the wallpaper behind it */
  DW=DKw+2;DH=DKh+2; DOCKT=alloc(DW*DH*4);
  for(int j=0;j<DH;j++)for(int i=0;i<DW;i++){int wx=clampi(DKx-1+i,0,sw-1),wy=clampi(DKy-1+j,0,sh-1); DOCKT[j*DW+i]=0xff000000u|WALL[(wy+WOY)*BWd+wx+WOX];}
  boxblur(DOCKT,DW,DH,30.f*PS,1);
  for(int j=0;j<DH;j++)for(int i=0;i<DW;i++){
    u32 p=DOCKT[j*DW+i]; float r=(float)(p>>16&255),g=(float)(p>>8&255),b=(float)(p&255);
    float r2=1.4722f*r-.429f*g-.0432f*b, g2=-.1278f*r+1.171f*g-.0432f*b, b2=-.1278f*r-.429f*g+1.5568f*b;     /* saturate(1.6) */
    r2=clampf(r2,0.f,255.f)*.74f+255.f*.26f; g2=clampf(g2,0.f,255.f)*.74f+255.f*.26f; b2=clampf(b2,0.f,255.f)*.74f+255.f*.26f;
    int m=cov(sd_rr(i+.5f,j+.5f,1.f+DKw*.5f,1.f+DKh*.5f,DKw*.5f,DKh*.5f,9.8f*U));
    DOCKT[j*DW+i]=(u32)m<<24|(u32)((int)(r2+.5f)*m/255)<<16|(u32)((int)(g2+.5f)*m/255)<<8|(u32)((int)(b2+.5f)*m/255);}
}
void home_init(void){
  static const u8 zero[IPX*3]; u8 *raw=alloc((IPX*3+1)*IPX),*img=alloc(IPX*IPX*3); u32 *rgb=alloc(IPX*IPX*4);
  tbx0=alloc((sw+8)*4);tbx1=alloc((sw+8)*4);tbw=alloc((sw+8)*4); btmp=alloc((sh+sw+64)*4); MASK=alloc(IPX*IPX);
  IW=(int)(15.4f*U+.5f); if(IW<8)IW=8; pages=(ICON_GRID+PER-1)/PER; if(pages<1)pages=1;
  for(int y=0;y<IPX;y++)for(int x=0;x<IPX;x++)MASK[y*IPX+x]=cov(sd_rr(x+.5f,y+.5f,IPX*.5f,IPX*.5f,IPX*.5f,IPX*.5f,.225f*IPX));   /* border-radius: 22.5% */
  for(int i=0;i<ICON_N&&i<40;i++){
    IC[i].hi=alloc(IPX*IPX*4); IC[i].lo=alloc(IW*IW*4); IC[i].art=alloc(IPX*IPX*4);
    if(inflate_raw(ICON_Z+ICON_OFF[i],ICON_OFF[i+1]-ICON_OFF[i],raw,(IPX*3+1)*IPX)){for(int k=0;k<IPX*IPX;k++)rgb[k]=0x222222;}   /* (can not happen: .app img has background #222) */
    else{
      for(int y=0;y<IPX;y++){int t=raw[y*(IPX*3+1)];const u8*in=&raw[y*(IPX*3+1)+1];u8*o=&img[y*IPX*3];const u8*pr=y?&img[(y-1)*IPX*3]:zero;   /* PNG row filters */
        for(int x=0;x<IPX*3;x++){int a=x>=3?o[x-3]:0,b=pr[x],c=x>=3?pr[x-3]:0,p;
          if(t==0)p=0; else if(t==1)p=a; else if(t==2)p=b; else if(t==3)p=(a+b)>>1;
          else{int q=a+b-c,pa=q>a?q-a:a-q,pb=q>b?q-b:b-q,pc=q>c?q-c:c-q; p=(pa<=pb&&pa<=pc)?a:(pb<=pc?b:c);}
          o[x]=(u8)(in[x]+p);}}
      for(int k=0;k<IPX*IPX;k++)rgb[k]=(u32)img[k*3]<<16|(u32)img[k*3+1]<<8|img[k*3+2];}
    if(i==ICON_CLOCK){CLKFACE=alloc(IPX*IPX*4);memcpy(CLKFACE,rgb,IPX*IPX*4);}
    else ico_finish(i,rgb);}
  float lineH=1.211f*2.95f*U;
  for(int i=0;i<ICON_GRID&&i<40;i++){int k=i%PER,r=k/4,c=k%4;
    float fx=6.9f*U+23.6f*U*c, fy=19.f*U+((15.4f+1.4f)*U+lineH+6.4f*U)*r;
    IC[i].gx=(int)(fx+.5f);IC[i].gy=(int)(fy+.5f);
    label_make(&IC[i],ICON_NAME[i],fx+7.7f*U,fy+16.8f*U);}
  DKx=(int)(2.395f*U+.5f);DKw=(int)(95.21f*U+.5f);DKh=(int)(24.6f*U+.5f);DKy=sh-(int)(27.f*U+.5f);
  for(int j=0;j<ICON_DOCK&&ICON_GRID+j<40;j++){IC[ICON_GRID+j].gx=(int)(6.795f*U+23.67f*U*j+.5f);IC[ICON_GRID+j].gy=DKy+(int)(4.6f*U+.5f);}
  dock_make();
  layer_make(&FLATL,sw,sh); FLAT=FLATL.px; BW=(sw+3)/4;BH=(sh+3)/4; BLURT=alloc(BW*BH*4);
  clock_icon_update(now_ms());
}
/* ---- the home screen itself. ox: pager offset (px, <= 0). fly: the unlock fly-in is running, t seconds in. */
static void dot(float x,float y,float r,int a){if(Topq){PLOT=plot_bb;circ(SX+x,SY+y,r,0xffffff,a);}else{target_layer(&FLATL);circ(x,y,r,0xffffff,a);}}
static void home_draw(int ox,int fly,float t){
  int cur=clampi(ifloor(-ox/(float)sw+.5f),0,pages-1);
  for(int i=0;i<ICON_GRID;i++){
    Ico*c=&IC[i]; int p=i/PER,bx=p*sw+ox; if(bx>=sw||bx+sw<=0)continue;
    if(fly&&p==entP){
      int r=(i%PER)/4; float u=t-ENT_DELAY[r<6?r:5]; if(u<=0)continue;                      /* not started yet: invisible (opacity 0) */
      if(u<ENT_END){
        float s=1.f+(ENT_S0-1.f)*ent_curve(u),x,y,w,h; int op=u<.06f?(int)(u/.06f*256.f):256;      /* opacity .06s linear */
        int lop=(int)(clampf((u-.1f)/.14f,0.f,1.f)*256.f);                                       /* the label fades in .1s later, over .14s */
        fly_rect((float)(c->gx+bx),(float)c->gy,(float)IW,(float)IW,s,&x,&y,&w,&h); tex_draw(c->hi,IPX,IPX,x,y,w,h,op,s>1.6f);
        if(lop>0){fly_rect((float)(c->lx+bx),(float)c->ly,(float)c->lw,(float)c->lh,s,&x,&y,&w,&h);
          if(s>1.35f)tex_draw(c->l3.px,c->lw*3,c->lh*3,x,y,w,h,lop,s>1.6f); else tex_draw(c->l1.px,c->lw,c->lh,x,y,w,h,lop,0);}
        continue;}}
    if(!HIDE[i])tex_blit(c->lo,IW,IW,c->gx+bx,c->gy,256);   /* (the label always stays visible) */
    tex_blit(c->l1.px,c->lw,c->lh,c->lx+bx,c->ly,256);
  }
  int dy=0; if(fly){float ud=t-ENT_DOCK, k=ud<=0?1.f:(ud<ENT_END?ent_curve(ud):0.f); dy=(int)(ENT_DOCK_Y*PS*k+.5f);}   /* the dock rises from below */
  tex_blit(DOCKT,DW,DH,DKx-1,DKy-1+dy,256);
  for(int j=0;j<ICON_DOCK;j++){Ico*c=&IC[ICON_GRID+j]; if(!HIDE[ICON_GRID+j])tex_blit(c->lo,IW,IW,c->gx,c->gy+dy,256);}
  float d=1.8f*U,tot=pages*d+(pages-1)*2.f*U,x0=(sw-tot)*.5f;                                  /* .dots */
  for(int i=0;i<pages;i++)dot(x0+d*.5f+i*(d+2.f*U),sh-30.2f*U-d*.5f,d*.5f,i==cur?255:102);
}
int home_ox(void){return (int)(Ps<0?Ps-.5f:Ps+.5f);}
static int fb_ox=0x7fffffff; static u8 fb_hide[40];   /* what the copies were made for: the pager offset and the hidden icons */
void flat_sharp(void){tgt_flat(); memset(FLAT,0,(u32)sw*sh*4); home_draw(home_ox(),0,0.f);}   /* the still copy of the home screen */
void flat_build(void){   /* the lock-down transition and the app windows: a still copy of the home screen and a blurred one (HOME_BLUR 22px, kept at 1/4 size) */
  flat_sharp();
  for(int y=0;y<BH;y++)for(int x=0;x<BW;x++){int a=0,r=0,g=0,b=0;
    for(int j=0;j<4;j++)for(int i=0;i<4;i++){int sx=x*4+i,sy=y*4+j; if(sx>=sw||sy>=sh)continue; u32 p=FLAT[sy*sw+sx];a+=p>>24;r+=p>>16&255;g+=p>>8&255;b+=p&255;}
    BLURT[y*BW+x]=(u32)(a>>4)<<24|(u32)(r>>4)<<16|(u32)(g>>4)<<8|(u32)(b>>4);}
  boxblur(BLURT,BW,BH,22.f*PS/4.f,0);
  fb_ox=home_ox(); for(int i=0;i<40;i++)fb_hide[i]=HIDE[i];
}
void flat_refresh(void){int d=fb_ox!=home_ox(); for(int i=0;i<40;i++)if(fb_hide[i]!=HIDE[i])d=1; if(d)flat_build();}
void flat_hide(int i,int on){if(i>=0&&i<40)HIDE[i]=(u8)on;}
void home_icon_rect(int i,float*x,float*y,float*s){Ico*c=&IC[i]; int bx=i<ICON_GRID?(i/PER)*sw+home_ox():0; *x=(float)(c->gx+bx);*y=(float)c->gy;*s=(float)IW;}
void home_snap_to(int i){if(i<ICON_GRID){Ps=Pt=-(float)(i/PER)*sw;Pv=0.f;Pmov=0;}}   /* scrollToIcon() */
int home_hit(int x,int y){   /* the icon (with its label) under a phone-local point; icons of the page that is on screen, then the dock */
  int m=IW/10;
  for(int i=0;i<ICON_GRID;i++){Ico*c=&IC[i]; int bx=(i/PER)*sw+home_ox(); if(bx>=sw||bx+sw<=0)continue;
    int ix=c->gx+bx; if(x>=ix-m&&x<ix+IW+m&&y>=c->gy&&y<c->ly+c->lh)return i;}
  for(int j=0;j<ICON_DOCK&&ICON_GRID+j<40;j++){Ico*c=&IC[ICON_GRID+j]; if(x>=c->gx&&x<c->gx+IW&&y>=c->gy&&y<c->gy+IW)return ICON_GRID+j;}
  return -1;}
void home_scene(float q){
  if(app_active()){   /* an app window is open / opening / closing: the still home screen, zoomed back, cross-fading into the blurred copy (script.js: home / homeB, paintH) */
    float k=app_homeK(),sharp=app_sharp(),cx=sw*.5f,cy=sh*.5f; tgt_bb();
    if(sharp>0.f)tex_draw(FLAT,sw,sh,cx-cx*k,cy-cy*k,sw*k,sh*k,(int)(sharp*256.f),0);
    if(sharp<1.f)tex_draw(BLURT,BW,BH,cx-cx*k,cy-cy*k,BW*4.f*k,BH*4.f*k,(int)((1.f-sharp)*256.f),0);
    return;}
  if(lockingDown){   /* homeTo(q): scale .88 -> 1, the sharp copy fades out below q=1, the blurred one fades in then out (script.js homeTo) */
    float k=HOME_AWAY+(1.f-HOME_AWAY)*q, sharp=clampf((q-.5f)*2.f,0.f,1.f), bo=(q*1.6f<1.f?q*1.6f:1.f)*(1.f-sharp), cx=sw*.5f,cy=sh*.5f;
    tgt_bb();
    if(sharp>0.f)tex_draw(FLAT,sw,sh,cx-cx*k,cy-cy*k,sw*k,sh*k,(int)(sharp*256.f),0);
    if(bo>0.f)tex_draw(BLURT,BW,BH,cx-cx*k,cy-cy*k,BW*4.f*k,BH*4.f*k,(int)(bo*256.f),0);
    return;}
  if(locked)return;
  tgt_bb(); home_draw(home_ox(),entering,(float)(u32)(NOW-ent_t0)*1e-6f);
}
float band(float x){float mn=-(float)(pages-1)*sw; return x>0?x*.35f:x<mn?mn+(x-mn)*.35f:x;}   /* rubber band at the ends */
int pspring(float dt){   /* P = { K: 320, D: 34 } */
  int n=(int)(dt/.004f); if(n*.004f<dt)n++; if(n<1)n=1; float h=dt/n;
  for(int i=0;i<n;i++){Pv+=(-320.f*(Ps-Pt)-34.f*Pv)*h;Ps+=Pv*h;}
  if(fabs_(Pv)>6.f*PS||fabs_(Ps-Pt)>.2f*PS)return 1;
  Ps=Pt;Pv=0; return 0;}
