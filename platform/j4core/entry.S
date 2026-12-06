/* Blueberry OS - Galaxy J4 Core (MSM8937, 32-bit ARM) entry.
   The Samsung bootloader (LK) loads this at 0x80008000 and jumps to it with the MMU and caches off, r2 = pointer to the device tree.
   It looks like a 32-bit ARM Linux zImage on purpose: LK checks the magic at +0x24 and reads the "end of zImage" word at +0x2c to find the
   device tree that is appended after the kernel. That word must equal the stock zImage size (DTB_OFF, passed in by the Makefile). */
    .arm
    .section .text.start, "ax"
    .global _start
_start:
    b       reset                   /* +0x00 */
    .rept   8
    mov     r0, r0                  /* +0x04 .. +0x20: the stock kernel starts with the same no-ops */
    .endr
    .word   0x016f2818              /* +0x24 zImage magic */
    .word   0                       /* +0x28 zImage start */
    .word   DTB_OFF                 /* +0x2c zImage end = where the appended device trees begin */
reset:
    cpsid   aif, #0x13              /* SVC mode, all interrupts off (everything is polled) */
    mov     r4, r0
    mov     r5, r1
    mov     r6, r2                  /* keep the boot arguments */
    mrc     p15, 0, r0, c1, c0, 0   /* SCTLR: normal (low) vectors */
    bic     r0, r0, #0x2000
    mcr     p15, 0, r0, c1, c0, 0
    ldr     r0, =vectors
    mcr     p15, 0, r0, c12, c0, 0  /* VBAR */
    isb
    ldr     sp, =0x81000000
    ldr     r0, =__bss_start
    ldr     r1, =__bss_end
    mov     r2, #0
1:  cmp     r0, r1
    strcc   r2, [r0], #4
    bcc     1b
    mov     r0, r4
    mov     r1, r5
    mov     r2, r6
    bl      j4_main
2:  wfe
    b       2b

/* Exceptions never hang the probe: an undefined instruction or a bus abort skips the instruction (the result register keeps its value) */
    .balign 32
vectors:
    b       reset
    b       h_und
    b       h_hang
    b       h_pabt
    b       h_dabt
    b       h_hang
    b       h_hang
    b       h_hang
h_und:  movs    pc, lr              /* lr = next instruction */
h_pabt: b       h_hang
h_dabt: subs    pc, lr, #4          /* lr = faulting instruction + 8: continue after it */
h_hang: b       h_hang
    .ltorg
