/* host stand-ins for the x86 ports the kernel reads (deterministic clock + CMOS) */
static unsigned char host_cmos_sel; static unsigned host_pit_n;
static void host_outb(unsigned short p, unsigned char v){ if(p==0x70) host_cmos_sel=v; }
static unsigned char host_inb(unsigned short p){
  if(p==0x71){ switch(host_cmos_sel){case 0:return 30;case 2:return 15;case 4:return 14;case 7:return 5;case 8:return 12;case 9:return 26;case 0x0B:return 6;} return 0; }
  if(p==0x40) return (unsigned char)((host_pit_n++)*37);
  return 0; }
