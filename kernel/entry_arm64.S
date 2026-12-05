/* Blueberry OS - AArch64 entry for the QEMU "virt" machine.
   The file starts with the arm64 "Image" header, so QEMU (-kernel) and UTM ("Kernel Image") load it at RAM_BASE + 0x80000 = 0x40080000.
   What it does: drop from EL2 to EL1 if needed, enable FP/SIMD, clear bss, build a tiny identity page table
   (0-1 GB = device, 1-4 GB = cached RAM, plus the high PCIe window), turn on MMU + caches, call arm_main(). */
    .section .text.start, "ax"
    .global _start
_start:
    b       reset                   /* code0 */
    .long   0                       /* code1 */
    .quad   0x80000                 /* text_offset */
    .quad   __image_size            /* image_size */
    .quad   0x2                     /* flags: little endian, 4K pages */
    .quad   0                       /* res2 */
    .quad   0                       /* res3 */
    .quad   0                       /* res4 */
    .ascii  "ARM\x64"               /* magic */
    .long   0                       /* res5 */

reset:
    msr     daifset, #0xf           /* no interrupts: everything is polled */
    mrs     x0, CurrentEL
    lsr     x0, x0, #2
    cmp     x0, #2
    b.ne    el1_entry
    /* started in EL2: configure it and "return" into EL1 */
    mov     x0, #0x80000000         /* HCR_EL2.RW = 1 (EL1 is AArch64) */
    msr     hcr_el2, x0
    mov     x0, #0x33ff             /* CPTR_EL2: do not trap FP/SIMD */
    msr     cptr_el2, x0
    mov     x0, #3                  /* CNTHCTL_EL2: EL1 may read the counters */
    msr     cnthctl_el2, x0
    msr     cntvoff_el2, xzr
    mov     x0, #0x3c5              /* SPSR_EL2: EL1h, D A I F masked */
    msr     spsr_el2, x0
    adr     x0, el1_entry
    msr     elr_el2, x0
    eret

el1_entry:
    mov     x0, #0x300000           /* CPACR_EL1.FPEN = 3: floating point is used everywhere */
    msr     cpacr_el1, x0
    isb
    adrp    x0, vectors
    add     x0, x0, :lo12:vectors
    msr     vbar_el1, x0
    isb
    /* clear bss (16 bytes at a time, both ends are 16-byte aligned) */
    adrp    x0, __bss_start
    add     x0, x0, :lo12:__bss_start
    adrp    x1, __bss_end
    add     x1, x1, :lo12:__bss_end
1:  cmp     x0, x1
    b.hs    2f
    stp     xzr, xzr, [x0], #16
    b       1b
2:  adrp    x0, stack_top
    add     x0, x0, :lo12:stack_top
    mov     sp, x0

    /* ---- page table: one level-1 table, 1 GB blocks (39-bit address space) ---- */
    adrp    x0, pgtbl
    add     x0, x0, :lo12:pgtbl
    mov     x1, #0x401              /* block, AF, attr0 = device-nGnRnE */
    movk    x1, #0x60, lsl #48      /* + never execute */
    str     x1, [x0]                /* 0x00000000: UART, RTC, fw_cfg, PCIe window, low ECAM */
    mov     x1, #0x705              /* block, AF, inner shareable, attr1 = normal write-back */
    movk    x1, #0x4000, lsl #16
    str     x1, [x0, #8]            /* 0x40000000: RAM */
    mov     x2, #0x40000000
    add     x1, x1, x2
    str     x1, [x0, #16]           /* 0x80000000 */
    add     x1, x1, x2
    str     x1, [x0, #24]           /* 0xc0000000 */
    mov     x1, #0x401
    movk    x1, #0x40, lsl #32
    movk    x1, #0x60, lsl #48
    str     x1, [x0, #0x800]        /* 0x4000000000: high PCIe ECAM */
    dsb     sy

    mov     x1, #0xff00             /* MAIR_EL1: attr0 = device, attr1 = normal write-back */
    msr     mair_el1, x1
    mrs     x1, id_aa64mmfr0_el1
    and     x1, x1, #0xf            /* PARange -> TCR.IPS */
    lsl     x1, x1, #32
    mov     x2, #0x3519             /* T0SZ=25, WB cacheable walks, inner shareable, 4K, no TTBR1 */
    movk    x2, #0x80, lsl #16
    orr     x1, x1, x2
    msr     tcr_el1, x1
    msr     ttbr0_el1, x0
    isb
    tlbi    vmalle1
    dsb     sy
    isb
    mrs     x1, sctlr_el1
    mov     x2, #0x1005             /* M (MMU), C (data cache), I (instruction cache) */
    orr     x1, x1, x2
    mov     x2, #0x0002             /* clear A (alignment check), WXN, EE, E0E */
    movk    x2, #0x0308, lsl #16
    bic     x1, x1, x2
    msr     sctlr_el1, x1
    isb

    bl      arm_main
3:  wfe
    b       3b

/* u32 probe_read32(addr): reads a word; if the bus aborts (nothing there) the exception handler returns 0xFFFFFFFF */
    .global probe_read32
probe_read32:
probe_ldr:
    ldr     w0, [x0]
probe_done:
    ret

/* ---- exception vectors: every entry reports the exception on the screen (exc.c) ---- */
    .macro  ventry n
    .balign 128
    mov     x0, #\n
    b       exc_entry
    .endm
    .balign 2048
vectors:
    ventry 0
    ventry 1
    ventry 2
    ventry 3
    ventry 4
    ventry 5
    ventry 6
    ventry 7
    ventry 8
    ventry 9
    ventry 10
    ventry 11
    ventry 12
    ventry 13
    ventry 14
    ventry 15

exc_entry:
    mrs     x1, elr_el1
    adr     x2, probe_ldr
    cmp     x1, x2
    b.ne    5f
    adr     x2, probe_done          /* the probe read failed: skip it, return all ones */
    msr     elr_el1, x2
    mov     w0, #-1
    eret
5:  adrp    x4, stack_top
    add     x4, x4, :lo12:stack_top
    mov     sp, x4
    mrs     x1, esr_el1
    mrs     x2, elr_el1
    mrs     x3, far_el1
    bl      exc_handler
6:  wfe
    b       6b

    .section .bss
    .balign 4096
pgtbl:
    .skip   4096
    .balign 16
    .skip   65536
stack_top:
