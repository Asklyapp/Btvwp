.section .text.start
.global _start
_start:
    cli
    cld
    mov $0x9f000,%esp
    fninit
    mov $__bss_start,%edi
    mov $__bss_end,%ecx
    sub %edi,%ecx
    shr $2,%ecx
    xor %eax,%eax
    rep stosl
    push %ebx
    call kmain
1:  hlt
    jmp 1b
