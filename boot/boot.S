# Blueberry OS stage loader (2048 bytes). Loaded at 0x7C00 by El Torito or by mbr.bin.
# v2: reads the kernel in 2048-byte chunks into a low buffer (0x10000) and copies each chunk
# above 1 MB (0x100000) using "unreal mode", so the kernel is no longer limited to ~560 KB.
.intel_syntax noprefix
.code16
.set VBEINFO,  0x8400
.set MODEINFO, 0x8800
.set BOOTINFO, 0x8A00
.set KDEST,    0x100000
.set BOUNCE,   0x10000
.text
start:
    cli
    cld
    .byte 0xEA
    .word main
    .word 0
.org 8
kmagic:   .long 0xB1BEBE44
klba:     .long 0          # in 2048-byte sectors (patched by mkiso)
kchunks:  .long 0          # number of 2048-byte chunks
main:
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7C00
    mov BYTE PTR [v_drive], dl
    mov BYTE PTR [v_unit], 1
    cmp esi, 0x42535542          # came from the USB/disk MBR?
    jne .Lcd
    mov BYTE PTR [v_unit], 4
.Lcd:
    sti
    # A20 line (must be on BEFORE we copy above 1 MB)
    mov ax, 0x2401
    int 0x15
    in al, 0x92
    or al, 2
    and al, 0xFE
    out 0x92, al
    mov ax, WORD PTR [kchunks]
    mov WORD PTR [v_left], ax
    mov eax, DWORD PTR [klba]
    movzx ebx, BYTE PTR [v_unit]
    imul eax, ebx
    mov DWORD PTR [v_dap_lba], eax
    movzx ax, BYTE PTR [v_unit]
    mov WORD PTR [v_dap_count], ax
load:
    mov BYTE PTR [v_tries], 5
.Ltry:
    movzx ax, BYTE PTR [v_unit]
    mov WORD PTR [v_dap_count], ax
    mov si, OFFSET v_dap
    mov dl, BYTE PTR [v_drive]
    mov ah, 0x42
    int 0x13
    jnc .Lok
    xor ax, ax
    mov dl, BYTE PTR [v_drive]
    int 0x13
    dec BYTE PTR [v_tries]
    jnz .Ltry
    mov si, OFFSET msg_disk
    jmp fail
.Lok:
    call copy_chunk
    movzx eax, BYTE PTR [v_unit]
    add DWORD PTR [v_dap_lba], eax
    dec WORD PTR [v_left]
    jnz load

    # VESA: pick the best linear framebuffer mode
    xor ax, ax
    mov es, ax
    mov DWORD PTR [VBEINFO], 0x32454256      # 'VBE2'
    mov di, OFFSET VBEINFO
    mov ax, 0x4F00
    int 0x10
    cmp ax, 0x004F
    jne novideo
    mov ax, WORD PTR [VBEINFO+14]
    mov WORD PTR [v_list_off], ax
    mov ax, WORD PTR [VBEINFO+16]
    mov WORD PTR [v_list_seg], ax
scan:
    mov fs, WORD PTR [v_list_seg]
    mov si, WORD PTR [v_list_off]
    mov cx, WORD PTR fs:[si]
    cmp cx, 0xFFFF
    je chosen
    add WORD PTR [v_list_off], 2
    mov WORD PTR [v_cur], cx
    xor ax, ax
    mov es, ax
    mov di, OFFSET MODEINFO
    mov ax, 0x4F01
    int 0x10
    xor bx, bx
    mov ds, bx
    cmp ax, 0x004F
    jne scan
    mov ax, WORD PTR [MODEINFO]
    and ax, 0x0091
    cmp ax, 0x0091
    jne scan
    cmp BYTE PTR [MODEINFO+27], 6
    jne scan
    mov al, BYTE PTR [MODEINFO+25]
    cmp al, 32
    je .Lbpp
    cmp al, 24
    jne scan
.Lbpp:
    mov si, OFFSET v_prefs
    mov bl, 10                 # score
.Lfind:
    mov ax, WORD PTR [si]
    test ax, ax
    jz scan
    cmp ax, WORD PTR [MODEINFO+18]
    jne .Lnx
    mov ax, WORD PTR [si+2]
    cmp ax, WORD PTR [MODEINFO+20]
    je .Lhit
.Lnx:
    add si, 4
    sub bl, 2
    jmp .Lfind
.Lhit:
    cmp BYTE PTR [MODEINFO+25], 32
    jne .Lcmp
    inc bl
.Lcmp:
    cmp bl, BYTE PTR [v_best_score]
    jbe scan
    mov BYTE PTR [v_best_score], bl
    mov ax, WORD PTR [v_cur]
    mov WORD PTR [v_best], ax
    jmp scan
chosen:
    cmp BYTE PTR [v_best_score], 0
    je novideo
    xor ax, ax
    mov es, ax
    mov cx, WORD PTR [v_best]
    mov di, OFFSET MODEINFO
    mov ax, 0x4F01
    int 0x10
    cmp ax, 0x004F
    jne novideo
    mov bx, WORD PTR [v_best]
    or bx, 0x4000
    mov ax, 0x4F02
    int 0x10
    cmp ax, 0x004F
    jne novideo
    xor ax, ax
    mov ds, ax
    # boot info: fb, pitch, width, height, bpp, rpos, gpos, bpos (dwords)
    mov eax, DWORD PTR [MODEINFO+40]
    mov DWORD PTR [BOOTINFO], eax
    movzx eax, WORD PTR [MODEINFO+16]
    mov si, 0x8820              # MODEINFO+32 (field positions)
    mov di, 2
    cmp WORD PTR [VBEINFO+4], 0x0300
    jb .Lold
    cmp WORD PTR [MODEINFO+50], 0
    je .Lold
    movzx eax, WORD PTR [MODEINFO+50]
    mov si, 0x8837              # MODEINFO+55
.Lold:
    mov DWORD PTR [BOOTINFO+4], eax
    movzx eax, WORD PTR [MODEINFO+18]
    mov DWORD PTR [BOOTINFO+8], eax
    movzx eax, WORD PTR [MODEINFO+20]
    mov DWORD PTR [BOOTINFO+12], eax
    movzx eax, BYTE PTR [MODEINFO+25]
    mov DWORD PTR [BOOTINFO+16], eax
    movzx eax, BYTE PTR [si]
    mov DWORD PTR [BOOTINFO+20], eax
    movzx eax, BYTE PTR [si+2]
    mov DWORD PTR [BOOTINFO+24], eax
    movzx eax, BYTE PTR [si+4]
    mov DWORD PTR [BOOTINFO+28], eax

    cli
    lgdt [v_gdtr]
    mov eax, cr0
    or al, 1
    mov cr0, eax
    .byte 0x66, 0xEA            # jmp dword 0x08:pm
    .long pm
    .word 0x08

novideo:
    mov si, OFFSET msg_video
fail:
    xor ax, ax
    mov ds, ax
.Lp:
    lodsb
    test al, al
    jz .Lhalt
    mov ah, 0x0E
    mov bx, 7
    int 0x10
    jmp .Lp
.Lhalt:
    hlt
    jmp .Lhalt

# copy one 2048-byte chunk from BOUNCE (0x10000) to [v_dest] (above 1 MB), then v_dest += 2048.
# Enters protected mode just long enough to give FS a 4 GB limit ("unreal mode"), then returns to
# real mode so the BIOS can keep being used. Done again for every chunk (BIOS calls may reset it).
copy_chunk:
    cli
    lgdt [v_gdtr]
    mov eax, cr0
    or al, 1
    mov cr0, eax
    jmp .Lu1
.Lu1:
    mov ax, 0x10
    mov fs, ax
    mov eax, cr0
    and al, 0xFE
    mov cr0, eax
    jmp .Lu2
.Lu2:
    mov esi, BOUNCE
    mov edi, DWORD PTR [v_dest]
    mov ecx, 512
.Lcp:
    mov eax, DWORD PTR fs:[esi]
    mov DWORD PTR fs:[edi], eax
    add esi, 4
    add edi, 4
    dec ecx
    jnz .Lcp
    mov DWORD PTR [v_dest], edi
    sti
    ret

.code32
pm:
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    mov esp, 0x7C00
    mov ebx, BOOTINFO
    mov eax, KDEST
    jmp eax

.code16
.balign 8
v_gdt:
    .quad 0
    .quad 0x00CF9A000000FFFF
    .quad 0x00CF92000000FFFF
v_gdtr:
    .word v_gdtr - v_gdt - 1
    .long v_gdt
v_prefs:  .word 1024,768, 1280,720, 1280,800, 800,600, 640,480, 0,0
v_drive:  .byte 0
v_unit:   .byte 1
v_tries:  .byte 0
v_best_score: .byte 0
v_left:   .word 0
v_cur:    .word 0
v_best:   .word 0
v_list_off: .word 0
v_list_seg: .word 0
v_dest:   .long KDEST
.balign 4
v_dap:
    .byte 16, 0
v_dap_count: .word 1
    .word 0                     # offset
    .word 0x1000                # segment -> 0x10000 bounce buffer
v_dap_lba:   .long 0, 0
msg_disk:  .asciz "Blueberry: disk read error"
msg_video: .asciz "Blueberry: no suitable VESA graphics mode"
.org 2048
