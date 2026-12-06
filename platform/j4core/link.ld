ENTRY(_start)
SECTIONS{
 . = 0x80008000;
 .text : { *(.text.start) *(.text*) }
 .rodata : { *(.rodata*) }
 .data : { *(.data*) }
 . = ALIGN(4);
 __bss_start = .;
 .bss : { *(.bss*) *(COMMON) }
 . = ALIGN(4);
 __bss_end = .;
 /DISCARD/ : { *(.comment) *(.note*) *(.ARM.attributes) *(.eh_frame*) }
}
