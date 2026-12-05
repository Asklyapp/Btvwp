ENTRY(_start)
SECTIONS{
 . = 0x40080000;
 __image_start = .;
 .text : { *(.text.start) *(.text*) }
 .rodata : { *(.rodata*) }
 .data : { *(.data*) }
 . = ALIGN(4096);
 __bss_start = .;
 .bss : { *(.bss*) *(COMMON) }
 . = ALIGN(16);
 __bss_end = .;
 __image_end = .;
 __image_size = __image_end - __image_start;
 /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) *(.ARM.attributes) }
}
