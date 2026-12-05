#ifndef BB_POINTER_H
#define BB_POINTER_H
/* pointer state shared by the PS/2 mouse and the USB touch/tablet drivers */
extern int mx,my,mb,pb,evd,evu,touch_only;
void mouse_init(void);
int mouse_poll(void);
#endif
