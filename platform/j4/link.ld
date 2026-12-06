ENTRY(_start)
SECTIONS{
 . = 0x80008000;
 .text : { *(.text.start) *(.text*) }
 .rodata : { *(.rodata*) }
 .data : { *(.data*) }
 . = ALIGN(4096);
 __bss_start = .;
 .bss : { *(.bss*) *(COMMON) }
 . = ALIGN(16);
 __bss_end = .;
 /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) *(.ARM.attributes) *(.ARM.exidx*) *(.ARM.extab*) }
}
