/* Blueberry OS - xHCI (USB 3.x host) driver + HID touch/tablet/mouse input.
   Written to be polled (no interrupts). Identity-mapped memory, 32-bit.
   Limits: root-port devices only (no hubs), one controller, <=4 pointer endpoints. */
typedef unsigned int u32; typedef unsigned char u8; typedef unsigned short u16; typedef int s32;
extern int mx,my,mb,pb,evd,evu,SW,SH,touch_only;
extern char dbgA[64],dbgB[64],dbgC[64];
extern u32 now_us(void); extern u32 now_ms(void); extern void wait_ms(u32 ms);
extern void *memset(void*,int,unsigned); extern void *memcpy(void*,const void*,unsigned);
int usb_events;

#ifdef __aarch64__
/* ARM (QEMU "virt"): PCI config space is memory mapped (ECAM), and nothing assigned the BARs, so usb_init does it.
   All memory used for DMA sits below 4 GB, so the 32-bit pointer casts below are fine. */
#define BARRIER() __asm__ volatile("dsb sy":::"memory")
extern u32 probe_read32(unsigned long addr);   /* entry_arm64.S: reads a word, returns 0xFFFFFFFF if the bus aborts */
static unsigned long ecam;
static u32 pci_r(int b,int d,int f,int o){return *(volatile u32*)(ecam+(((unsigned long)b<<20)|((unsigned long)d<<15)|((unsigned long)f<<12)|(unsigned long)(o&0xFFC)));}
static void pci_w(int b,int d,int f,int o,u32 v){*(volatile u32*)(ecam+(((unsigned long)b<<20)|((unsigned long)d<<15)|((unsigned long)f<<12)|(unsigned long)(o&0xFFC)))=v;}
static int nbus=256;   /* how many PCI buses the ECAM window covers (reading past it would abort) */
static int pci_find_ecam(void){   /* "virt" has the ECAM window at one of two places depending on the memory size */
  static const unsigned long cand[2]={0x4010000000UL,0x3f000000UL};
  for(int i=0;i<2;i++){u32 id=probe_read32(cand[i]); if(id!=0xFFFFFFFFu&&id!=0){ecam=cand[i];nbus=i==0?256:16;return 1;}}
  return 0;}
static u32 mmio_next=0x10000000u;   /* start of the 32-bit PCI memory window */
static void pci_assign_bar0(int b,int d,int f){
  u32 bar=pci_r(b,d,f,0x10); if((bar&1)||(bar&~0xFu))return;   /* I/O bar, or already assigned */
  int is64=((bar>>1)&3)==2;
  pci_w(b,d,f,0x10,0xFFFFFFFFu); u32 m=pci_r(b,d,f,0x10); u32 size=~(m&~0xFu)+1u; if(!size)return;
  mmio_next=(mmio_next+size-1)&~(size-1);
  pci_w(b,d,f,0x10,mmio_next); if(is64)pci_w(b,d,f,0x14,0);
  mmio_next+=size;}
#define PCI_FIXUP(b,d,f) pci_assign_bar0(b,d,f)
#else
#define BARRIER() __asm__ volatile("":::"memory")
static inline void outl(u16 p,u32 v){__asm__ volatile("outl %0,%1"::"a"(v),"Nd"(p));}
static inline u32 inl(u16 p){u32 v;__asm__ volatile("inl %1,%0":"=a"(v):"Nd"(p));return v;}
static u32 pci_r(int b,int d,int f,int o){outl(0xCF8,0x80000000u|((u32)b<<16)|((u32)d<<11)|((u32)f<<8)|(o&0xFC));return inl(0xCFC);}
static void pci_w(int b,int d,int f,int o,u32 v){outl(0xCF8,0x80000000u|((u32)b<<16)|((u32)d<<11)|((u32)f<<8)|(o&0xFC));outl(0xCFC,v);}
#define PCI_FIXUP(b,d,f) ((void)0)
#endif

/* ---- tiny string builder for on-screen diagnostics ---- */
static void dset(char*d,const char*s){int i=0;while(s[i]&&i<62){d[i]=s[i];i++;}d[i]=0;}
static void dcat(char*d,const char*s){int i=0;while(d[i])i++;int j=0;while(s[j]&&i<62)d[i++]=s[j++];d[i]=0;}
static void dnum(char*d,u32 v){char t[12];int n=0;do{t[n++]='0'+v%10;v/=10;}while(v);char o[12];int k=0;while(n)o[k++]=t[--n];o[k]=0;dcat(d,o);}
static void dhex(char*d,u32 v){char o[12];int k=0;o[k++]='0';o[k++]='x';int started=0;for(int s=28;s>=0;s-=4){int n=(v>>s)&15;if(n||started||s==0){started=1;o[k++]="0123456789abcdef"[n];}}o[k]=0;dcat(d,o);}

static void dhex8(char*d,u8 v){const char*h="0123456789abcdef";char o[3];o[0]=h[v>>4];o[1]=h[v&15];o[2]=0;dcat(d,o);}

/* ---- MMIO + memory ---- */
static volatile u8 *xcap,*xop,*xrt,*xdb;
static inline u32 R(volatile u8*b,u32 o){return *(volatile u32*)(b+o);}
static inline void W(volatile u8*b,u32 o,u32 v){*(volatile u32*)(b+o)=v;}
static u32 umem;
#ifdef __aarch64__
static const u32 UBASE=0x40400000u,UEND=0x40500000u;   /* USB DMA memory: 1 MB at RAM_BASE + 4 MB */
#else
static const u32 UBASE=0x200000,UEND=0x300000;
#endif
static void *ualloc(u32 size,u32 align){umem=(umem+align-1)&~(align-1);void*p=(void*)umem;umem+=size;if(umem>UEND)return (void*)UEND;memset(p,0,size);return p;}
static int wait_clr(volatile u8*b,u32 o,u32 m,u32 ms){u32 t=now_ms();while(now_ms()-t<ms){if(!(R(b,o)&m))return 1;}return 0;}
static int wait_set(volatile u8*b,u32 o,u32 m,u32 ms){u32 t=now_ms();while(now_ms()-t<ms){if(R(b,o)&m)return 1;}return 0;}

/* ---- rings ---- */
typedef struct{volatile u32*t;u32 phys;int n,enq,cyc;}Ring;
static void ring_init(Ring*r){r->t=ualloc(64*16,64);r->phys=(u32)r->t;r->n=64;r->enq=0;r->cyc=1;}
static u32 ring_push(Ring*r,u32 d0,u32 d1,u32 d2,u32 d3){
  volatile u32*t=r->t+r->enq*4; u32 ph=r->phys+r->enq*16;
  t[0]=d0;t[1]=d1;t[2]=d2;BARRIER();t[3]=d3|(u32)r->cyc;r->enq++;
  if(r->enq==r->n-1){volatile u32*l=r->t+(r->n-1)*4;l[0]=r->phys;l[1]=0;l[2]=0;BARRIER();l[3]=(6u<<10)|2u|(u32)r->cyc;r->cyc^=1;r->enq=0;}
  return ph;}
#define EVN 64
static volatile u32*evr; static u32 evphys; static int evdeq,evccs; static Ring cr;
static int ev_get(u32*e){
  volatile u32*t=evr+evdeq*4; if((int)(t[3]&1)!=evccs)return 0;
  e[0]=t[0];e[1]=t[1];e[2]=t[2];e[3]=t[3];
  evdeq++; if(evdeq==EVN){evdeq=0;evccs^=1;}
  W(xrt,0x38,(evphys+evdeq*16)|8u);W(xrt,0x3C,0);return 1;}

/* ---- pointer devices ---- */
typedef struct{int valid,bit,size,rel,page;s32 lmin,lmax;}Fld;
typedef struct{int rid,bits;Fld x,y,tip,btn;}Cand;
typedef struct{int active,slot,dci,mps,errs,has_ids,rid,abs,digi,ucp,uaddr,uls,umps,uifn,rbytes,ueh;Fld x,y,tip,btn;Ring ring;u8*buf;u8 last[64];int lastv;}PDev;
static PDev pd[4]; static int npd,usb_changed,xrunning;
static void pd_queue(PDev*p){ring_push(&p->ring,(u32)p->buf,0,(u32)p->mps,(1u<<10)|(1u<<5)|(1u<<2));BARRIER();W(xdb,(u32)p->slot*4,(u32)p->dci);}
static u32 getbits(const u8*b,int bit,int size){u32 v=0;for(int i=0;i<size&&i<32;i++){int bi=bit+i;if((bi>>3)>=1000)break;v|=(u32)((b[bi>>3]>>(bi&7))&1)<<i;}return v;}
static s32 fval(const u8*b,int off,const Fld*f){u32 v=getbits(b,off+f->bit,f->size);if(f->lmin<0&&f->size<32&&((v>>(f->size-1))&1))v|=~0u<<f->size;return (s32)v;}
static int clampi_(int v,int lo,int hi){return v<lo?lo:v>hi?hi:v;}
static int usb_reports;
static void handle_report(PDev*p){
  const u8*b=p->buf; int off=0; int ox=mx,oy=my,od=pb;
  if(p->has_ids){if(b[0]!=p->rid)return;off=8;}
  if(p->ucp&&p->abs){ /* polled absolute device: GET_REPORT returns the same idle position forever; ignore repeats so it can't override other pointers */
    int same=p->lastv; for(int i=0;i<p->rbytes&&i<64;i++){ if(p->last[i]!=b[i])same=0; p->last[i]=b[i]; }
    if(!p->lastv){p->lastv=1;return;} /* first report is just the baseline */
    if(same)return; }
  usb_reports++;
  int down=0;
  if(p->tip.valid)down=(int)(getbits(b,off+p->tip.bit,1)&1); else if(p->btn.valid)down=(int)(getbits(b,off+p->btn.bit,1)&1);
  if(p->abs){
    s32 vx=fval(b,off,&p->x),vy=fval(b,off,&p->y);
    s32 rx=p->x.lmax-p->x.lmin,ry=p->y.lmax-p->y.lmin;
    if(rx>0&&ry>0){
      u32 ux=(u32)(vx-p->x.lmin),uy=(u32)(vy-p->y.lmin);
      mx=clampi_((int)(ux*(u32)(SW-1)/(u32)rx),0,SW-1); my=clampi_((int)(uy*(u32)(SH-1)/(u32)ry),0,SH-1);
    }
  } else {
    mx=clampi_(mx+fval(b,off,&p->x),0,SW-1); my=clampi_(my+fval(b,off,&p->y),0,SH-1);
  }
  if(down&&!pb)evd=1; if(!down&&pb)evu=1; pb=down; mb=down;
  if(mx!=ox||my!=oy||down!=od){
    usb_changed=1; usb_events++;
    dset(dbgC,"rpt:");for(int i=0;i<8;i++){dcat(dbgC," ");dhex8(dbgC,b[i]);}dcat(dbgC," #");dnum(dbgC,(u32)usb_reports);}
}
static void pd_event(const u32*e){
  u32 slot=e[3]>>24,dci=(e[3]>>16)&31;
  for(int i=0;i<npd;i++){PDev*p=&pd[i];if(!p->active||(u32)p->slot!=slot||(u32)p->dci!=dci)continue;
    u32 cc=(e[2]>>24)&255;
    if(cc==1||cc==13){handle_report(p);pd_queue(p);} else {p->errs++; if(p->errs<40)pd_queue(p); else p->active=0;}
    return;}}
static int wait_ev(int wtype,u32 slot,u32 epid,u32*out,u32 ms){
  u32 t0=now_ms();
  while(now_ms()-t0<ms){u32 e[4];
    if(ev_get(e)){int ty=(e[3]>>10)&63;
      if(ty==wtype){if(ty==33){memcpy(out,e,16);return 1;}
        if((e[3]>>24)==slot&&((e[3]>>16)&31)==epid){memcpy(out,e,16);return 1;}}
      if(ty==32)pd_event(e);}}
  return 0;}
static int xcmd(u32 d0,u32 d1,u32 d2,u32 d3,u32*slot_out){
  ring_push(&cr,d0,d1,d2,d3);BARRIER();W(xdb,0,0);
  u32 e[4];if(!wait_ev(33,0,0,e,1500))return -1;
  if(slot_out)*slot_out=e[3]>>24; return (int)((e[2]>>24)&255);}

/* ---- devices ---- */
typedef struct{u32 slot,port,speed;int csz;Ring ep0;u8*inctx,*devctx,*buf;}Dev;
static Dev devs[8]; static int ndev,csz; static u32*dcbaa;
static inline volatile u32*CTX(u8*base,int idx){return (volatile u32*)(base+idx*csz);}
static int ctrl(Dev*d,u8 rt,u8 rq,u16 wv,u16 wi,u16 wl,void*buf){
  int in=(rt&0x80)!=0; u32 trt=wl?(in?3u:2u):0u;
  ring_push(&d->ep0,(u32)rt|((u32)rq<<8)|((u32)wv<<16),(u32)wi|((u32)wl<<16),8,(2u<<10)|(1u<<6)|(trt<<16));
  if(wl)ring_push(&d->ep0,(u32)buf,0,wl,(3u<<10)|((in?1u:0u)<<16));
  ring_push(&d->ep0,0,0,0,(4u<<10)|(1u<<5)|(((wl&&in)?0u:1u)<<16));
  BARRIER();W(xdb,d->slot*4,1);
  u32 e[4];if(!wait_ev(32,d->slot,1,e,1500))return -1;
  int cc=(int)((e[2]>>24)&255);return (cc==1||cc==13)?0:-cc;}
static int addr_dev(Dev*d,u32 port,u32 speed){
  u32 slot=0;int cc=xcmd(0,0,0,(9u<<10),&slot);
  if(cc!=1||slot==0||slot>16){dset(dbgB,"enable slot failed cc=");dnum(dbgB,(u32)cc);return -1;}
  d->slot=slot;d->port=port;d->speed=speed;
  d->devctx=ualloc((u32)csz*32,64);dcbaa[slot*2]=(u32)d->devctx;dcbaa[slot*2+1]=0;
  ring_init(&d->ep0);d->inctx=ualloc((u32)csz*33,64);d->buf=ualloc(1024,1024);
  u32 mps=(speed==3)?64:(speed>=4)?512:8;
  volatile u32*c=CTX(d->inctx,0);c[1]=3;
  volatile u32*s=CTX(d->inctx,1);s[0]=(speed<<20)|(1u<<27);s[1]=port<<16;
  volatile u32*e=CTX(d->inctx,2);e[1]=(3u<<1)|(4u<<3)|(mps<<16);e[2]=d->ep0.phys|1u;e[3]=0;e[4]=8;
  BARRIER();
  cc=xcmd((u32)d->inctx,0,0,(11u<<10)|(slot<<24),0);
  if(cc!=1){dset(dbgB,"address dev failed cc=");dnum(dbgB,(u32)cc);return -2;}
  if(speed<3){ /* full/low speed: learn real EP0 packet size */
    if(ctrl(d,0x80,6,0x0100,0,8,d->buf)==0){u32 m0=d->buf[7];
      if(speed==1&&m0!=8&&(m0==16||m0==32||m0==64)){
        memset(d->inctx,0,(u32)csz*33);CTX(d->inctx,0)[1]=2;
        volatile u32*e2=CTX(d->inctx,2);e2[1]=(3u<<1)|(4u<<3)|(m0<<16);BARRIER();
        xcmd((u32)d->inctx,0,0,(13u<<10)|(slot<<24),0);}}}
  return 0;}

/* ---- HID report descriptor parser ---- */
static Cand cands[6]; static int ncand,hdr_ids;
static Cand*cand_for(int rid){for(int i=0;i<ncand;i++)if(cands[i].rid==rid)return &cands[i];
  if(ncand<6){memset(&cands[ncand],0,sizeof(Cand));cands[ncand].rid=rid;return &cands[ncand++];}return 0;}
static void parse_desc(const u8*d,int n){
  static u16 cur[256]; memset(cur,0,sizeof cur); ncand=0;hdr_ids=0;
  u32 page=0;s32 lmin=0,lmax=0;u32 rsz=0,rcnt=0,rid=0;u32 us[32];int nus=0;u32 umin=0,umax=0;int urange=0;int i=0;
  while(i<n){u8 pfx=d[i];
    if(pfx==0xFE){i+=3+(i+1<n?d[i+1]:0);continue;}
    int sz=pfx&3;if(sz==3)sz=4;int type=(pfx>>2)&3,tag=pfx>>4;u32 uv=0;
    for(int k=0;k<sz&&i+1+k<n;k++)uv|=(u32)d[i+1+k]<<(8*k);
    s32 sv=(sz==1)?(s32)(signed char)uv:(sz==2)?(s32)(short)uv:(s32)uv; i+=1+sz;
    if(type==1){switch(tag){case 0:page=uv;break;case 1:lmin=sv;break;case 2:lmax=(lmin<0)?sv:(s32)uv;break;
        case 7:rsz=uv;break;case 8:rid=uv&255;hdr_ids=1;break;case 9:rcnt=uv;break;}}
    else if(type==2){switch(tag){case 0:if(nus<32)us[nus++]=uv&0xFFFF;break;case 1:umin=uv&0xFFFF;urange=1;break;case 2:umax=uv&0xFFFF;break;}}
    else if(type==0){
      if(tag==8){u32 fl=uv;
        for(u32 k=0;k<rcnt;k++){u32 u;
          if(nus)u=(int)k<nus?us[k]:us[nus-1]; else if(urange)u=umin+((k<=umax-umin)?k:(umax-umin)); else u=0;
          if(!(fl&1)&&(fl&2)){Cand*c=cand_for((int)rid);
            if(c){Fld*f=0;
              if(page==1&&u==0x30)f=&c->x; else if(page==1&&u==0x31)f=&c->y;
              else if(page==9&&u==1)f=&c->btn; else if(page==0x0D&&u==0x42)f=&c->tip;
              if(f&&!f->valid){f->valid=1;f->bit=cur[rid];f->size=(int)rsz;f->lmin=lmin;f->lmax=lmax;f->rel=(fl>>2)&1;f->page=(int)page;}}}
          cur[rid]=(u16)(cur[rid]+rsz);}}
      nus=0;urange=0;}
  }
  for(int q=0;q<ncand;q++)cands[q].bits=cur[cands[q].rid];
}
static Cand*pick_cand(void){
  for(int i=0;i<ncand;i++)if(cands[i].x.valid&&cands[i].y.valid&&!cands[i].x.rel&&(cands[i].tip.valid||cands[i].btn.valid))return &cands[i];
  for(int i=0;i<ncand;i++)if(cands[i].x.valid&&cands[i].y.valid)return &cands[i];
  return 0;}

static u32 ivl(u32 speed,u32 b){
  if(b==0)b=1;
  if(speed>=3){u32 v=b-1;return v>15?15:v;}
  u32 x=b*8,l=0;while((1u<<(l+1))<=x)l++;if(l<3)l=3;if(l>10)l=10;return l;}
static int cfg_ep(Dev*d,PDev*p,u32 epaddr,u32 mps,u32 interval){
  u32 dci=(epaddr&15)*2+1;
  memset(d->inctx,0,(u32)csz*33);
  CTX(d->inctx,0)[1]=1u|(1u<<dci);
  volatile u32*s=CTX(d->inctx,1);s[0]=(d->speed<<20)|(dci<<27);s[1]=d->port<<16;
  ring_init(&p->ring);
  volatile u32*e=CTX(d->inctx,(int)dci+1);
  e[0]=ivl(d->speed,interval)<<16;e[1]=(3u<<1)|(7u<<3)|(mps<<16);e[2]=p->ring.phys|1u;e[3]=0;e[4]=mps|(mps<<16);
  BARRIER();
  int cc=xcmd((u32)d->inctx,0,0,(12u<<10)|(d->slot<<24),0);
  if(cc!=1){dset(dbgB,"cfg endpoint failed cc=");dnum(dbgB,(u32)cc);return -1;}
  p->slot=(int)d->slot;p->dci=(int)dci;p->mps=(int)mps;return 0;}

typedef struct{u8 ifn,ep;u16 mps;u8 ivl;u16 rdlen;}Cl;
static int parse_cfg(const u8*b,u32 total,Cl*cl){
  int ncl=0,in_hid=0;u8 cif=0;u16 crd=0;int i=0;
  while(i+1<(int)total&&b[i]){u8 len=b[i],ty=b[i+1];
    if(ty==4){in_hid=(b[i+5]==3);cif=b[i+2];crd=0;}
    else if(ty==0x21&&in_hid&&len>=9)crd=b[i+7]|((u16)b[i+8]<<8);
    else if(ty==5&&in_hid&&len>=7&&(b[i+2]&0x80)&&(b[i+3]&3)==3&&ncl<4){
      cl[ncl].ifn=cif;cl[ncl].ep=b[i+2];cl[ncl].mps=(u16)((b[i+4]|((u16)b[i+5]<<8))&0x7FF);cl[ncl].ivl=b[i+6];cl[ncl].rdlen=crd;ncl++;}
    i+=len;}
  return ncl;}
static void enum_dev(Dev*d){
  u8*b=d->buf;
  if(ctrl(d,0x80,6,0x0100,0,18,b)){dset(dbgB,"get dev desc failed");return;}
  if(b[4]==9){dset(dbgB,"hub found (hubs unsupported)");return;}
  if(ctrl(d,0x80,6,0x0200,0,9,b)){dset(dbgB,"get cfg desc failed");return;}
  u32 total=b[2]|((u32)b[3]<<8);if(total>1000)total=1000;if(total<9)return;
  u8 cfgval=b[5];
  if(ctrl(d,0x80,6,0x0200,0,(u16)total,b)){dset(dbgB,"get cfg desc2 failed");return;}
  Cl cl[4];int ncl=parse_cfg(b,total,cl);
  if(!ncl){dset(dbgB,"device has no HID interface");return;}
  if(ctrl(d,0x00,9,cfgval,0,0,0)){dset(dbgB,"set config failed");return;}
  for(int k=0;k<ncl&&npd<4;k++){
    u16 rl=cl[k].rdlen;if(rl==0||rl>1000)continue;
    if(ctrl(d,0x81,6,0x2200,cl[k].ifn,rl,b)){dset(dbgB,"get report desc failed");continue;}
    parse_desc(b,rl);Cand*c=pick_cand();if(!c)continue;
    PDev*p=&pd[npd];memset(p,0,sizeof(PDev));
    p->has_ids=hdr_ids;p->rid=c->rid;p->x=c->x;p->y=c->y;p->tip=c->tip;p->btn=c->btn;
    p->abs=!c->x.rel;p->digi=(c->tip.valid&&c->tip.page==0x0D);
    p->buf=ualloc(cl[k].mps<64?64:cl[k].mps,1024);
    if(cfg_ep(d,p,cl[k].ep,cl[k].mps,cl[k].ivl))continue;
    p->active=1;npd++;if(p->digi)touch_only=1;
    pd_queue(p);}
}

/* ---- port helpers ---- */
#define PRT(p) (0x400u+((u32)(p)-1)*16u)
#define PSC_SAFE(v) ((v)&~((0x7Fu<<17)|(1u<<1)|(1u<<4)|(1u<<16)|(1u<<31)))
static void port_scan(u32 maxports){
  for(u32 p=1;p<=maxports;p++){u32 ps=R(xop,PRT(p));if(!(ps&(1u<<9))){W(xop,PRT(p),PSC_SAFE(ps)|(1u<<9));}}
  wait_ms(300);
  for(u32 p=1;p<=maxports&&ndev<8;p++){
    u32 ps=R(xop,PRT(p));if(!(ps&1))continue;
    if(!(ps&2)){
      W(xop,PRT(p),PSC_SAFE(ps)|(1u<<4));
      if(!wait_set(xop,PRT(p),1u<<21,600)){dset(dbgB,"port reset timeout");continue;}
      ps=R(xop,PRT(p));W(xop,PRT(p),PSC_SAFE(ps)|(1u<<21)|(1u<<17));wait_ms(40);ps=R(xop,PRT(p));
      if(!(ps&2)){continue;}}
    u32 speed=(ps>>10)&15;if(!speed)continue;
    dset(dbgB,"device on port ");dnum(dbgB,p);
    Dev*d=&devs[ndev];memset(d,0,sizeof(Dev));
    if(addr_dev(d,p,speed)==0){ndev++;enum_dev(d);}
  }}


/* ================= UHCI (USB 1.1) ================= */
#ifndef __aarch64__
static inline void o16(u16 p,u16 v){__asm__ volatile("outw %0,%1"::"a"(v),"Nd"(p));}
static inline u16 i16(u16 p){u16 v;__asm__ volatile("inw %1,%0":"=a"(v):"Nd"(p));return v;}
static inline void o8(u16 p,u8 v){__asm__ volatile("outb %0,%1"::"a"(v),"Nd"(p));}
#endif
typedef struct{u32 link,st,tok,buf;}TD;
typedef struct{int addr,ls,mps,eh;}UDev;
static int ectl(UDev*d,u8 rt,u8 rq,u16 wv,u16 wi,u16 wl,void*buf,u32 tmo);
static u16 ubase; static u32*uframes,*uqh; static TD*utd; static int uactive; static u8 usetup[16] __attribute__((aligned(16)));
#define TD_ERR 0x760000u
static int uctl(UDev*d,u8 rt,u8 rq,u16 wv,u16 wi,u16 wl,void*buf,u32 tmo){
  if(d->eh)return ectl(d,rt,rq,wv,wi,wl,buf,tmo);
  usetup[0]=rt;usetup[1]=rq;usetup[2]=(u8)wv;usetup[3]=(u8)(wv>>8);usetup[4]=(u8)wi;usetup[5]=(u8)(wi>>8);usetup[6]=(u8)wl;usetup[7]=(u8)(wl>>8);
  int n=0;TD*t=utd;int in=(rt&0x80)!=0;u32 ls=d->ls?(1u<<26):0;u32 A=(u32)d->addr<<8;
  t[n].st=(1u<<23)|(3u<<27)|ls;t[n].tok=(7u<<21)|A|0x2D;t[n].buf=(u32)usetup;n++;
  u32 tog=1,off=0;
  while(off<wl){u32 c=wl-off;if(c>(u32)d->mps)c=(u32)d->mps;if(n>=150)return -3;
    t[n].st=(1u<<23)|(3u<<27)|ls;t[n].tok=((c-1)<<21)|(tog<<19)|A|(in?0x69u:0xE1u);t[n].buf=(u32)buf+off;n++;tog^=1;off+=c;}
  t[n].st=(1u<<23)|(3u<<27)|ls|(1u<<24);t[n].tok=(0x7FFu<<21)|(1u<<19)|A|((wl&&in)?0xE1u:0x69u);t[n].buf=0;n++;
  for(int i=0;i<n;i++)t[i].link=(i+1<n)?(((u32)&t[i+1])|4u):1u;
  BARRIER();uqh[1]=(u32)&t[0];BARRIER();
  u32 t0=now_ms();int res=-4;
  while(now_ms()-t0<tmo){int done=1;
    for(int i=0;i<n;i++){u32 st=t[i].st;
      if(st&(1u<<23)){done=0;break;}
      if(st&TD_ERR){res=-2;done=2;break;}}
    if(done==1){res=0;break;} if(done==2)break;}
  uqh[1]=1;BARRIER();
  return res;}
static void uhci_enum(UDev*d){
  u8*b=(u8*)ualloc(1024,1024);
  if(uctl(d,0x80,6,0x0100,0,18,b,300)){dset(dbgB,"usb: get dev desc failed");return;}
  if(b[4]==9){dset(dbgB,"usb: hub found (unsupported)");return;}
  if(uctl(d,0x80,6,0x0200,0,9,b,300)){dset(dbgB,"usb: get cfg failed");return;}
  u32 total=b[2]|((u32)b[3]<<8);if(total>1000)total=1000;if(total<9)return;u8 cfgval=b[5];
  if(uctl(d,0x80,6,0x0200,0,(u16)total,b,300)){dset(dbgB,"usb: get cfg2 failed");return;}
  Cl cl[4];int ncl=parse_cfg(b,total,cl);
  if(!ncl){dset(dbgB,"usb: no HID interface");return;}
  if(uctl(d,0x00,9,cfgval,0,0,0,300)){dset(dbgB,"usb: set config failed");return;}
  for(int k=0;k<ncl&&npd<4;k++){
    u16 rl=cl[k].rdlen;if(rl==0||rl>1000)continue;
    if(uctl(d,0x81,6,0x2200,cl[k].ifn,rl,b,300)){dset(dbgB,"usb: get report desc failed");continue;}
    parse_desc(b,rl);Cand*c=pick_cand();if(!c)continue;
    PDev*p=&pd[npd];memset(p,0,sizeof(PDev));
    p->has_ids=hdr_ids;p->rid=c->rid;p->x=c->x;p->y=c->y;p->tip=c->tip;p->btn=c->btn;
    p->abs=!c->x.rel;p->digi=(c->tip.valid&&c->tip.page==0x0D);
    p->ucp=1;p->ueh=d->eh;p->uaddr=d->addr;p->uls=d->ls;p->umps=d->mps;p->uifn=cl[k].ifn;
    p->rbytes=(c->bits+7)/8+(hdr_ids?1:0);if(p->rbytes<1)p->rbytes=1;if(p->rbytes>64)p->rbytes=64;
    p->buf=ualloc(64,64);p->active=1;npd++;if(p->digi)touch_only=1;}
}
#ifndef __aarch64__
static int uhci_start(int bus,int dev,int fn){
  u32 bar=pci_r(bus,dev,fn,0x20);
  if(!(bar&1)){dset(dbgB,"uhci bar is not I/O");return -1;}
  ubase=(u16)(bar&0xFFFC);
  pci_w(bus,dev,fn,0x04,(pci_r(bus,dev,fn,0x04)|0x5u)&~0x400u);
  pci_w(bus,dev,fn,0xC0,0x8F00u);pci_w(bus,dev,fn,0xC0,0x2000u);
  o16(ubase,4);wait_ms(20);o16(ubase,0);wait_ms(10);
  o16(ubase,2);{u32 t=now_ms();while((i16(ubase)&2)&&now_ms()-t<300);}
  umem=UBASE;npd=0;
  uframes=ualloc(4096,4096);uqh=ualloc(16,16);utd=ualloc(16*160,16);
  uqh[0]=1;uqh[1]=1;
  for(int i=0;i<1024;i++)uframes[i]=((u32)uqh)|2u;
  o16(ubase+4,0);o16(ubase+2,0x3F);outl(ubase+8,(u32)uframes);o16(ubase+6,0);o8(ubase+0xC,0x40);
  o16(ubase,0xC1);wait_ms(30);
  int seen=0,addr=1;
  for(int p=0;p<8;p++){
    u16 pr=(u16)(ubase+0x10+2*p);u16 ps=i16(pr);
    if(ps==0xFFFF||!(ps&0x80))break;
    if(!(ps&1))continue; seen++;
    o16(pr,0x200);wait_ms(60);o16(pr,0);wait_ms(10);o16(pr,0x0E);wait_ms(20);
    ps=i16(pr);if(!(ps&4)){dset(dbgB,"uhci: port not enabled");continue;}
    UDev d;d.addr=0;d.ls=(ps>>8)&1;d.mps=8;d.eh=0;
    u8*b8=(u8*)ualloc(64,64);
    if(uctl(&d,0x80,6,0x0100,0,8,b8,300)){dset(dbgB,"uhci: first desc read failed");continue;}
    if(b8[7]==16||b8[7]==32||b8[7]==64)d.mps=b8[7];
    if(uctl(&d,0x00,5,(u16)addr,0,0,0,300)){dset(dbgB,"uhci: set address failed");continue;}
    wait_ms(20);d.addr=addr++;
    dset(dbgB,"uhci: device on port ");dnum(dbgB,(u32)p);
    uhci_enum(&d);
  }
  if(!seen){dset(dbgB,"uhci: no devices on its ports");return 0;}
  if(npd){uactive=1;return npd;}
  return 0;}
#endif


/* ================= EHCI (USB 2.0, high speed) =================
   Polled, async schedule only. Control transfers go through one queue head;
   pointer devices are read with HID GET_REPORT, same as the UHCI path. */
static volatile u8 *ecap,*eop; static volatile u32 *eqh,*eqtd;
static u8 esetup[16] __attribute__((aligned(16)));
static void e_async(int on){
  u32 c=R(eop,0); c=on?(c|0x20u):(c&~0x20u); W(eop,0,c);
  u32 t=now_ms(); while(now_ms()-t<50){ if((int)((R(eop,4)>>15)&1)==on)break; } }
static void e_td(int i,int last,u32 pid,u32 tog,u32 len,u32 buf){
  volatile u32*t=eqtd+i*8;
  t[0]=last?1u:(u32)(eqtd+(i+1)*8); t[1]=1;
  t[2]=(tog<<31)|(len<<16)|(last?(1u<<15):0u)|(3u<<10)|(pid<<8)|0x80u;
  t[3]=buf; for(int k=1;k<5;k++)t[3+k]=(buf&~0xFFFu)+0x1000u*(u32)k; }
static int ectl(UDev*d,u8 rt,u8 rq,u16 wv,u16 wi,u16 wl,void*buf,u32 tmo){
  int in=(rt&0x80)!=0;
  esetup[0]=rt;esetup[1]=rq;esetup[2]=(u8)wv;esetup[3]=(u8)(wv>>8);esetup[4]=(u8)wi;esetup[5]=(u8)(wi>>8);esetup[6]=(u8)wl;esetup[7]=(u8)(wl>>8);
  int n=0;
  e_async(0);
  e_td(n++,0,2u,0,8,(u32)esetup);
  if(wl)e_td(n++,0,in?1u:0u,1,wl,(u32)buf);
  e_td(n++,1,(wl&&in)?0u:1u,1,0,0);
  eqh[1]=(u32)d->addr|(2u<<12)|(1u<<14)|(1u<<15)|((u32)d->mps<<16);
  eqh[2]=1u<<30; eqh[3]=0; eqh[4]=(u32)eqtd; eqh[5]=1; eqh[6]=0;
  for(int k=7;k<12;k++)eqh[k]=0;
  BARRIER(); e_async(1);
  u32 t0=now_ms(); int res=-4;
  while(now_ms()-t0<tmo){ int done=1;
    for(int i=0;i<n;i++){u32 st=eqtd[i*8+2]; if(st&0x80){done=0;break;} if(st&0x78){res=-2;done=2;break;}}
    if(done==1){res=0;break;} if(done==2)break; }
  return res; }
static void ehci_stop(void){
  if(!eop)return;
  W(eop,0,R(eop,0)&~0x21u); wait_set(eop,4,1u<<12,50); W(eop,0x40,0); }
static int ehci_start(int bus,int dev,int fn){
  PCI_FIXUP(bus,dev,fn);
  u32 bar=pci_r(bus,dev,fn,0x10);
  if(bar&1){dset(dbgB,"ehci bar is I/O?");return -1;}
  pci_w(bus,dev,fn,0x04,(pci_r(bus,dev,fn,0x04)|0x6u)&~0x400u);
  ecap=(volatile u8*)(bar&~0xFu); u32 caplen=*(volatile u8*)ecap;
  u32 hcs=R(ecap,4),hcc=R(ecap,8); eop=ecap+caplen; u32 np=hcs&15;
  if(!np){dset(dbgB,"ehci reports 0 ports");return -1;}
  /* take ownership from BIOS */
  u32 eecp=(hcc>>8)&255; int guard=0;
  while(eecp>=0x40&&guard++<16){u32 c=pci_r(bus,dev,fn,(int)eecp);
    if((c&255)==1){pci_w(bus,dev,fn,(int)eecp,c|(1u<<24));
      u32 t=now_ms();while((pci_r(bus,dev,fn,(int)eecp)&(1u<<16))&&now_ms()-t<1000);
      pci_w(bus,dev,fn,(int)eecp+4,0);}
    eecp=(c>>8)&255;}
  W(eop,0,R(eop,0)&~1u); wait_set(eop,4,1u<<12,200);
  W(eop,0,2); if(!wait_clr(eop,0,2,500)){dset(dbgB,"ehci reset timeout");return -2;}
  umem=UBASE;ndev=0;npd=0;
  eqh=ualloc(64,32); eqtd=ualloc(32*4,32);
  eqh[0]=((u32)eqh)|2u; eqh[1]=(1u<<15)|(1u<<14)|(2u<<12)|(64u<<16); eqh[2]=1u<<30; eqh[4]=1; eqh[5]=1;
  W(eop,0x10,0); W(eop,8,0); W(eop,0x18,(u32)eqh);
  BARRIER();
  W(eop,0,(8u<<16)|1u);
  if(!wait_clr(eop,4,1u<<12,500)){dset(dbgB,"ehci would not start");return -3;}
  W(eop,0x40,1); wait_ms(20);
  dset(dbgB,"ehci running, ports=");dnum(dbgB,np);
  for(u32 p=0;p<np;p++){u32 a=0x44+4*p,v=R(eop,a);if(!(v&(1u<<12)))W(eop,a,(v&~0x2Au)|(1u<<12));}
  wait_ms(150);
  int addr=1,seen=0;
  for(u32 p=0;p<np&&ndev<8;p++){
    u32 a=0x44+4*p,ps=R(eop,a);
    if(!(ps&1))continue; seen++;
    if(((ps>>10)&3)==1){W(eop,a,(ps&~0x2Au)|(1u<<13));continue;} /* low speed: companion */
    W(eop,a,(ps&~0x2Au&~4u)|(1u<<8)); wait_ms(60);
    ps=R(eop,a); W(eop,a,ps&~0x2Au&~(1u<<8));
    {u32 t=now_ms();while((R(eop,a)&(1u<<8))&&now_ms()-t<200);}
    wait_ms(20); ps=R(eop,a);
    if(!(ps&4)){W(eop,a,(ps&~0x2Au)|(1u<<13));dset(dbgB,"ehci: full-speed dev, handed to companion");continue;}
    UDev d;d.addr=0;d.ls=0;d.mps=64;d.eh=1;
    u8*b8=(u8*)ualloc(64,64);
    if(ectl(&d,0x80,6,0x0100,0,8,b8,300)){dset(dbgB,"ehci: first desc read failed");continue;}
    if(ectl(&d,0x00,5,(u16)addr,0,0,0,300)){dset(dbgB,"ehci: set address failed");continue;}
    wait_ms(10);d.addr=addr++;ndev++;
    dset(dbgB,"ehci: device on port ");dnum(dbgB,p+1);
    uhci_enum(&d);
  }
  if(!seen){dset(dbgB,"ehci: no devices on its ports");return 0;}
  if(npd){uactive=1;return (int)npd;}
  return 0;}

static void xhci_stop(void){ if(!xop)return; W(xop,0,R(xop,0)&~1u); wait_set(xop,4,1,200); }

static int xhci_start(int bus,int dev,int fn){
  PCI_FIXUP(bus,dev,fn);
  u32 bar=pci_r(bus,dev,fn,0x10);
  if(bar&1){dset(dbgB,"xhci bar is I/O?");return -1;}
  if(((bar>>1)&3)==2&&pci_r(bus,dev,fn,0x14)){dset(dbgB,"xhci bar above 4GB (unsupported)");return -1;}
  u32 base=bar&~0xFu;
  u32 id=pci_r(bus,dev,fn,0);
  pci_w(bus,dev,fn,0x04,(pci_r(bus,dev,fn,0x04)|0x6u)&~0x400u);
  if((id&0xFFFF)==0x8086){u32 a=pci_r(bus,dev,fn,0xDC),b2=pci_r(bus,dev,fn,0xD4);
    if(a)pci_w(bus,dev,fn,0xD8,a); if(b2)pci_w(bus,dev,fn,0xD0,b2);}
  xcap=(volatile u8*)base;u32 caplen=*(volatile u8*)xcap;
  u32 hcs1=R(xcap,4),hcs2=R(xcap,8),hcc=R(xcap,0x10);
  xop=xcap+caplen;xrt=xcap+(R(xcap,0x18)&~0x1Fu);xdb=xcap+(R(xcap,0x14)&~3u);
  csz=(hcc&4)?64:32;u32 maxports=hcs1>>24,slots=hcs1&255;if(slots>16)slots=16;if(slots==0){dset(dbgB,"xhci reports 0 slots");return -1;}
  /* take ownership from BIOS */
  u32 xecp=(hcc>>16)&0xFFFF,off=xecp*4;int guard=0;
  while(xecp&&guard++<32){u32 c=R(xcap,off);
    if((c&255)==1){W(xcap,off,c|(1u<<24));wait_clr(xcap,off,1u<<16,1000);W(xcap,off+4,0xE0000000u);}
    u32 nx=(c>>8)&255;if(!nx)break;off+=nx*4;}
  /* reset */
  u32 cmdr=R(xop,0);if(cmdr&1){W(xop,0,cmdr&~1u);wait_set(xop,4,1,500);}
  W(xop,0,2);wait_clr(xop,0,2,1000);
  if(!wait_clr(xop,4,1u<<11,1000)){dset(dbgB,"xhci reset timeout");return -2;}
  umem=UBASE;ndev=0;npd=0;
  W(xop,0x38,slots);
  dcbaa=ualloc((slots+1)*8,64);
  u32 spb=((hcs2>>27)&31)|(((hcs2>>21)&31)<<5);
  if(spb){u32*arr=ualloc(spb*8,64);for(u32 i=0;i<spb;i++){arr[i*2]=(u32)ualloc(4096,4096);}dcbaa[0]=(u32)arr;}
  ring_init(&cr);
  evr=ualloc(EVN*16,64);evphys=(u32)evr;evdeq=0;evccs=1;
  u32*erst=ualloc(16,64);erst[0]=evphys;erst[1]=0;erst[2]=EVN;erst[3]=0;
  W(xop,0x30,(u32)dcbaa);W(xop,0x34,0);
  W(xop,0x18,cr.phys|1u);W(xop,0x1C,0);
  W(xrt,0x28,1);W(xrt,0x38,evphys);W(xrt,0x3C,0);W(xrt,0x30,(u32)erst);W(xrt,0x34,0);
  BARRIER();
  W(xop,0,R(xop,0)|1u);
  if(!wait_clr(xop,4,1,1000)){dset(dbgB,"xhci would not start");return -3;}
  xrunning=1;
  dset(dbgB,"xhci running, ports=");dnum(dbgB,maxports);
  port_scan(maxports);
  return npd;}

void usb_init(void){
#ifdef __aarch64__
  if(!pci_find_ecam()){dset(dbgA,"usb: no PCI bus found");dset(dbgB,"is the machine type 'virt'?");return;}
#endif
  int nx=0,ne=0,nu=0,no=0;int fx[4][3];int nfx=0;int fe[4][3];int nfe=0;int fu[8][3];int nfu=0;
  #ifdef __aarch64__
  for(int b=0;b<nbus;b++)for(int d=0;d<32;d++)for(int f=0;f<8;f++){
#else
  for(int b=0;b<256;b++)for(int d=0;d<32;d++)for(int f=0;f<8;f++){
#endif
    u32 id=pci_r(b,d,f,0);
    if((id&0xFFFF)==0xFFFF){if(f==0)break;continue;}
    u32 cl=pci_r(b,d,f,8)>>8;
    if((cl&0xFFFF00)==0x0C0300){u32 pi=cl&255;
      if(pi==0x30){nx++;if(nfx<4){fx[nfx][0]=b;fx[nfx][1]=d;fx[nfx][2]=f;nfx++;}}
      else if(pi==0x20){ne++;if(nfe<4){fe[nfe][0]=b;fe[nfe][1]=d;fe[nfe][2]=f;nfe++;}}
      else if(pi==0){nu++;if(nfu<8){fu[nfu][0]=b;fu[nfu][1]=d;fu[nfu][2]=f;nfu++;}}else if(pi==0x10)no++;}
    if(f==0&&!((pci_r(b,d,0,0x0C)>>23)&1))break;}
  dset(dbgA,"usb ctrl: xhci ");dnum(dbgA,(u32)nx);dcat(dbgA," ehci ");dnum(dbgA,(u32)ne);
  dcat(dbgA," uhci ");dnum(dbgA,(u32)nu);dcat(dbgA," ohci ");dnum(dbgA,(u32)no);
  if(!nfx&&!nfe&&!nfu){dset(dbgB,no?"only ohci found (unsupported)":"no usb controller found");return;}
  for(int i=0;i<nfx;i++){int r=xhci_start(fx[i][0],fx[i][1],fx[i][2]);
    if(r>0){dset(dbgB,"touch/pointer devices: ");dnum(dbgB,(u32)npd);dcat(dbgB,touch_only?" (touch)":" (tablet/mouse)");return;}
    xhci_stop();}
  for(int i=0;i<nfe;i++){int r=ehci_start(fe[i][0],fe[i][1],fe[i][2]);
    if(r>0){dset(dbgB,"ehci pointer devices: ");dnum(dbgB,(u32)npd);dcat(dbgB,touch_only?" (touch)":" (tablet/mouse)");return;}
    ehci_stop();}
#ifndef __aarch64__
  for(int i=0;i<nfu;i++){int r=uhci_start(fu[i][0],fu[i][1],fu[i][2]);
    if(r>0){dset(dbgB,"uhci pointer devices: ");dnum(dbgB,(u32)npd);dcat(dbgB,touch_only?" (touch)":" (tablet/mouse)");return;}}
#endif
  if(!dbgB[0])dset(dbgB,"no usb pointer device found");
}
static u32 ulast,ugap=4000;   /* touch poll gap in us: grows when polling is slow (emulated USB), so it can not starve drawing */
int usb_poll(void){
  usb_changed=0;
  if(uactive){u32 n=now_us();
    if(n-ulast>=ugap){ulast=n;
      for(int i=0;i<npd;i++){PDev*p=&pd[i];if(!p->active||!p->ucp)continue;
        UDev ud;ud.addr=p->uaddr;ud.ls=p->uls;ud.mps=p->umps;ud.eh=p->ueh;
        if(uctl(&ud,0xA1,1,(u16)((1<<8)|p->rid),(u16)p->uifn,(u16)p->rbytes,p->buf,20)==0){p->errs=0;handle_report(p);}
        else if(++p->errs>60)p->active=0;}
      {u32 c=now_us()-n; ugap=c*3; if(ugap<4000)ugap=4000; if(ugap>16000)ugap=16000;}}
    return usb_changed;}
  if(!xrunning)return 0;
  u32 e[4];int n=0;
  while(n++<16&&ev_get(e)){if(((e[3]>>10)&63)==32)pd_event(e);}
  return usb_changed;}
