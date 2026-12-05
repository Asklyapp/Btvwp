/* Blueberry OS - heap
   bb is at 4 MB, everything else is carved after it and never freed. */
#include "heap.h"
#include "kstring.h"

static u32 heap;
void heap_init(u32 start){heap=start;}
void *alloc(u32 n){heap=(heap+63)&~63u;void*p=(void*)(unsigned long)heap;heap+=n;memset(p,0,n);return p;}
