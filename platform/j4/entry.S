/* Blueberry OS - Galaxy J4 Core (MSM8937) entry, 32-bit ARM.
   The file starts with a Linux zImage header so the Samsung bootloader accepts it as the kernel:
   zImage magic at +0x24, end word at +0x2c = end of the STOCK zImage, so the bootloader still finds the appended device trees. */
    .arm
    .section .text.start, "ax"
    .global _start
_start:
    .rept 8
    .word   0xe1a00000              /* nops, like a real zImage */
    .endr
    b       reset                   /* +0x20 */
    .word   0x016f2818              /* +0x24 zImage magic */
    .word   0                       /* +0x28 start */
    .word   0x009c61e0              /* +0x2c end = size of the stock zImage (device trees follow it) */
    .word   0x04030201              /* +0x30 endian marker */
reset:
    cpsid   aif, #0x13              /* SVC mode, no interrupts */
    ldr     sp, =stack_top
    mrc     p15,0,r0,c1,c0,0        /* MMU, caches, alignment check, branch predictor, high vectors: off */
    ldr     r1, =0x3807
    bic     r0, r0, r1
    mcr     p15,0,r0,c1,c0,0
    isb
    mov     r0, #0
    mcr     p15,0,r0,c7,c5,0        /* invalidate I-cache */
    mcr     p15,0,r0,c7,c5,6        /* invalidate branch predictor */
    mcr     p15,0,r0,c8,c7,0        /* invalidate TLB */
    dsb
    isb
    /* clean + invalidate the whole data cache by set/way (standard ARMv7 routine) */
    mrc     p15,1,r0,c0,c0,1        /* CLIDR */
    ands    r3, r0, #0x7000000
    mov     r3, r3, lsr #23
    beq     dc_done
    mov     r10, #0
dc_l1:
    add     r2, r10, r10, lsr #1
    mov     r1, r0, lsr r2
    and     r1, r1, #7
    cmp     r1, #2
    blt     dc_skip
    mcr     p15,2,r10,c0,c0,0       /* CSSELR */
    isb
    mrc     p15,1,r1,c0,c0,0        /* CCSIDR */
    and     r2, r1, #7
    add     r2, r2, #4
    ldr     r4, =0x3ff
    ands    r4, r4, r1, lsr #3
    clz     r5, r4
    ldr     r7, =0x7fff
    ands    r7, r7, r1, lsr #13
dc_l2:
    mov     r9, r4
dc_l3:
    orr     r11, r10, r9, lsl r5
    orr     r11, r11, r7, lsl r2
    mcr     p15,0,r11,c7,c14,2      /* DCCISW */
    subs    r9, r9, #1
    bge     dc_l3
    subs    r7, r7, #1
    bge     dc_l2
dc_skip:
    add     r10, r10, #2
    cmp     r3, r10
    bgt     dc_l1
dc_done:
    dsb
    isb
    /* clear bss */
    ldr     r0, =__bss_start
    ldr     r1, =__bss_end
    mov     r2, #0
1:  cmp     r0, r1
    strlo   r2, [r0], #4
    blo     1b
    /* exception vectors */
    ldr     r0, =vectors
    mcr     p15,0,r0,c12,c0,0       /* VBAR */
    /* floating point + NEON on (the UI uses float) */
    mrc     p15,0,r0,c1,c0,2
    orr     r0, r0, #0xf00000
    mcr     p15,0,r0,c1,c0,2
    isb
    mov     r0, #0x40000000
    vmsr    fpexc, r0
    /* page table: 1 MB sections, identity map. 0x80000000-0xBFFFFFFF = cached RAM, everything else = device */
    ldr     r4, =pgtbl
    mov     r0, #0
    ldr     r5, =0xC16              /* device, no execute */
    ldr     r6, =0x1C0E             /* normal, write-back, full access */
pt_l:
    mov     r1, r0, lsl #20
    cmp     r0, #0x800
    blo     pt_dev
    cmp     r0, #0xC00
    blo     pt_ram
pt_dev:
    orr     r1, r1, r5
    b       pt_st
pt_ram:
    orr     r1, r1, r6
pt_st:
    str     r1, [r4, r0, lsl #2]
    add     r0, r0, #1
    cmp     r0, #4096
    blt     pt_l
    dsb
    mcr     p15,0,r4,c2,c0,0        /* TTBR0 (table walks non-cacheable: safe) */
    mov     r0, #0
    mcr     p15,0,r0,c2,c0,2        /* TTBCR */
    mvn     r0, #0
    mcr     p15,0,r0,c3,c0,0        /* DACR: all domains manager */
    mcr     p15,0,r0,c8,c7,0        /* TLB invalidate */
    dsb
    isb
    mrc     p15,0,r0,c1,c0,0
    ldr     r1, =0x1805             /* M, C, Z, I */
    orr     r0, r0, r1
    ldr     r1, =0x30002002         /* A, V, TRE, AFE off */
    bic     r0, r0, r1
    mcr     p15,0,r0,c1,c0,0
    isb
    bl      j4_main
3:  wfe
    b       3b

    .balign 32
vectors:
    b exc_0
    b exc_1
    b exc_2
    b exc_3
    b exc_4
    b exc_5
    b exc_6
    b exc_7
exc_0: mov r0,#0 ; b exc_common
exc_1: mov r0,#1 ; b exc_common
exc_2: mov r0,#2 ; b exc_common
exc_3: mov r0,#3 ; b exc_common
exc_4: mov r0,#4 ; b exc_common
exc_5: mov r0,#5 ; b exc_common
exc_6: mov r0,#6 ; b exc_common
exc_7: mov r0,#7 ; b exc_common
exc_common:
    mov     r1, lr
    ldr     sp, =stack_top
    bl      j4_exc
4:  wfe
    b       4b

    .ltorg
    .section .bss
    .balign 16384
    .global pgtbl
pgtbl:
    .skip   16384
    .balign 16
    .skip   65536
stack_top:
