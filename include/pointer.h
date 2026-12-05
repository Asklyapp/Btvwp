#ifndef BB_POINTER_H
#define BB_POINTER_H
/* pointer state shared by the PS/2 mouse and the USB touch/tablet drivers */
extern int mx,my,mb,pb,evd,evu,touch_only;
void mouse_init(void);
int mouse_poll(void);
/* the ONE touch/pointer entry for ui/ and the kernel: input_init() once at start, input_poll() every frame (returns nonzero if something happened).
   It polls every input device this build has (PS/2, USB touch/tablet, later the phone touchscreen) and fills mx,my,mb,evd,evu. */
void input_init(void);
int input_poll(void);
#endif
