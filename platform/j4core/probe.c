/* Blueberry OS - J4 Core stage 1: "probe". Not the UI yet.
   Finds the screen buffer the bootloader left (display controller registers, then the device tree), draws red/green/blue bars,
   prints the numbers it found as hex on the screen, and moves a bar from the timer (proves the clock runs).
   The hex rows, top to bottom (index in the first column):
     0 r0   1 r1   2 r2 (device tree pointer)   3 first word at r2 (D00DFEED = a device tree)
     4-7 the 4 words of the "splash" reserved-memory reg property (0 if none)
     8 CNTFRQ   9 counter at start
     A-E  for the 5 pipes VIG0,RGB0,RGB1,DMA0,DMA1: SRC0_ADDR            F-13: STRIDE            14-18: IMG_SIZE (height<<16|width)
     19 chosen FORMAT   1A chosen UNPACK   1B chosen buffer   1C live ms
   DEADDEAD in a row means that read faulted. */
typedef unsigned int u32; typedef unsigned char u8;

static inline u32 rd(u32 a){ u32 v=0xDEADDEAD; __asm__ volatile("ldr %0,[%1]":"+r"(v):"r"(a):"memory"); return v; }
static inline u32 cnt_lo(void){ u32 lo=0,hi=0; __asm__ volatile("mrrc p15,0,%0,%1,c14":"+r"(lo),"+r"(hi)); return lo; }
static inline u32 cntfrq(void){ u32 v=0; __asm__ volatile("mrc p15,0,%0,c14,c0,0":"+r"(v)); return v; }
static u32 be32(const u8*p){ return (u32)p[0]<<24|(u32)p[1]<<16|(u32)p[2]<<8|p[3]; }

static u32 fb,stride,W=720,H=1480,rpos=16,gpos=8,bpos=0;
static inline u32 col(u32 r,u32 g,u32 b){ return r<<rpos|g<<gpos|b<<bpos; }
static void rect(int x,int y,int w,int h,u32 c){
  if(!fb)return;
  for(int j=y;j<y+h&&j<(int)H;j++){ if(j<0)continue; volatile u32*p=(volatile u32*)(fb+j*stride); for(int i=x;i<x+w&&i<(int)W;i++) if(i>=0)p[i]=c; }
}
/* 5x7 glyphs: 0-9 A-F, then R, G */
static const u8 G[18][7]={
 {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},{30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,30,1,1,17,14},{6,8,16,30,17,17,14},{31,1,2,4,8,8,8},
 {14,17,17,14,17,17,14},{14,17,17,15,1,2,12},{14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},{28,18,17,17,17,18,28},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},
 {30,17,17,30,20,18,17},{14,17,16,23,17,17,15}};
#define SC 4
static void glyph(int x,int y,int g,u32 c){ for(int r=0;r<7;r++)for(int q=0;q<5;q++) if(G[g][r]>>(4-q)&1) rect(x+q*SC,y+r*SC,SC,SC,c); }
static void hex(int x,int y,u32 v,u32 c){ for(int i=0;i<8;i++) glyph(x+i*(6*SC),y,(v>>(28-4*i))&15,c); }
static int row;
static void line(u32 idx,u32 v){ int y=10+row*(9*SC); rect(10,y,6*SC*11,7*SC,col(0,0,0)); glyph(10,y,idx&15,col(120,120,120)); if(idx>15)glyph(10+6*SC,y-0,(idx>>4)&15,col(120,120,120)); hex(10+4*6*SC,y,v,col(255,255,255)); row++; }

static const u32 PIPE[5]={0x5000,0x15000,0x17000,0x25000,0x27000};
#define MDP 0x1A01000u

void j4_main(u32 r0,u32 r1,u32 r2){
  u32 freq=cntfrq(), c0=cnt_lo();
  u32 pa[5],ps[5],pz[5],pf[5],pu[5]; int pick=-1;
  for(int i=0;i<5;i++){ u32 b=MDP+PIPE[i]; pa[i]=rd(b+0x14); ps[i]=rd(b+0x24); pz[i]=rd(b+0x04); pf[i]=rd(b+0x30); pu[i]=rd(b+0x34);
    if(pick<0 && pa[i]>=0x80000000u && pa[i]<0xC0000000u && (ps[i]&0xFFFF)>=1200) pick=i; }
  /* device tree: look for a node with "splash" in its name and read its reg */
  u32 dt=r2, magic=rd(dt); if(magic!=0xEDFE0DD0u){ dt=0x81E00000u; magic=rd(dt); }
  u32 sreg[4]={0,0,0,0}; u32 spl=0;
  if(magic==0xEDFE0DD0u){
    const u8*h=(const u8*)dt; u32 off_struct=be32(h+8), off_str=be32(h+12);
    const u8*p=h+off_struct; int splash_node=0, depth=0, sd=-1;
    for(int guard=0;guard<200000;guard++){
      u32 t=be32(p); p+=4;
      if(t==1){ const char*n=(const char*)p; int len=0; while(n[len])len++; p+=(len+4)&~3; depth++;
        splash_node=0; for(int i=0;i+6<=len;i++) if(n[i]=='s'&&n[i+1]=='p'&&n[i+2]=='l'&&n[i+3]=='a'&&n[i+4]=='s'&&n[i+5]=='h') splash_node=1;
        if(splash_node)sd=depth; }
      else if(t==2){ if(depth==sd){splash_node=0;sd=-1;} depth--; }
      else if(t==3){ u32 len=be32(p), no=be32(p+4); p+=8; const char*pn=(const char*)(h+off_str+no);
        if(splash_node&&pn[0]=='r'&&pn[1]=='e'&&pn[2]=='g'&&pn[3]==0&&!spl){ spl=1; for(u32 i=0;i<4&&i*4<len;i++) sreg[i]=be32(p+i*4); }
        p+=(len+3)&~3; }
      else if(t==4){} else break; }
  }
  if(pick>=0){ fb=pa[pick]; stride=ps[pick]&0xFFFF; u32 w=pz[pick]&0xFFFF, hh=pz[pick]>>16; if(w>=300&&w<=1440&&hh>=300&&hh<=3000){W=w;H=hh;}
    /* unpack pattern: element N (byte N of a pixel) holds component 0=G 1=B 2=R 3=A */
    u32 u=pu[pick]; int ok=0; u32 rp=0,gp=0,bp=0;
    for(int n=0;n<4;n++){ u32 cc=(u>>(8*n))&0xFF; if(cc==2){rp=8*n;ok|=1;} else if(cc==0){gp=8*n;ok|=2;} else if(cc==1){bp=8*n;ok|=4;} }
    if(ok==7){rpos=rp;gpos=gp;bpos=bp;} }
  else if(spl){ fb=(sreg[0]==0&&sreg[1]!=0)?sreg[1]:sreg[0]; stride=W*4; }   /* 2-cell address (hi=0) or 1-cell address */
  if(!fb) for(;;)__asm__ volatile("wfe");

  rect(0,0,W,H,col(0,0,0));
  /* colour bars with letters: if the "R" bar is not red the channel order is wrong */
  rect(400,10,100,160,col(255,0,0));   glyph(425,80,16,col(255,255,255));
  rect(510,10,100,160,col(0,255,0));   glyph(535,80,17,col(0,0,0));
  rect(620,10,90,160,col(0,0,255));    glyph(640,80,11,col(255,255,255));
  rect(0,0,W,4,col(255,255,255)); rect(0,H-4,W,4,col(255,255,255)); rect(0,0,4,H,col(255,255,255)); rect(W-4,0,4,H,col(255,255,255));
  row=0;
  line(0,r0); line(1,r1); line(2,r2); line(3,magic);
  for(int i=0;i<4;i++) line(4+i,sreg[i]);
  line(8,freq); line(9,c0);
  for(int i=0;i<5;i++) line(0xA+i,pa[i]);
  for(int i=0;i<5;i++) line(0xF+i,ps[i]);
  for(int i=0;i<5;i++) line(0x14+i,pz[i]);
  line(0x19,pick>=0?pf[pick]:0); line(0x1A,pick>=0?pu[pick]:0); line(0x1B,fb);
  u32 f=freq?freq:19200000u, per=f/1000u, t0=cnt_lo(); int lastx=-1; u32 lastshow=0;
  for(;;){
    u32 el=cnt_lo()-t0; u32 ms=el/per;
    int x=(int)((ms/3u)%(W-80u));
    if(x!=lastx){ rect(lastx<0?0:lastx,H-80,60,60,col(0,0,0)); rect(x,H-80,60,60,col(255,160,0)); lastx=x; }
    if(ms-lastshow>=200||ms<lastshow){ lastshow=ms; int y=10+28*(9*SC); rect(10,y,6*SC*11,7*SC,col(0,0,0)); glyph(10,y,0xC,col(120,120,120)); glyph(10+6*SC,y,1,col(120,120,120)); hex(10+4*6*SC,y,ms,col(255,255,0)); }
  }
}
