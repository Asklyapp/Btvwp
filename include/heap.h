#ifndef BB_HEAP_H
#define BB_HEAP_H
#include "types.h"
/* bump allocator: everything is carved out after the screen buffer and never freed */
void heap_init(u32 start);
void *alloc(u32 n);
#endif
