/* Blueberry OS - Galaxy J4 Core input. NO touch driver yet (touch chip / bus unknown): the pointer variables exist so ui/ links, nothing moves them. */
#include "types.h"
#include "screen.h"
#include "pointer.h"
int mx,my,mb,pb,evd,evu,touch_only;
void mouse_init(void){mx=SX+sw/2; my=SY+sh*60/100;}
int mouse_poll(void){return 0;}
void input_init(void){mouse_init();}
int input_poll(void){return 0;}
