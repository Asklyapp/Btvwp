#ifndef BB_IO_H
#define BB_IO_H
#include "types.h"
#include "host_io.h"
static inline void outb(u16 p,u8 v){host_outb(p,v);}
static inline u8 inb(u16 p){return host_inb(p);}
#endif
