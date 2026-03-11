; boot.asm - k_os boot sector
;
; When we turn on the PC there is no OS yet.
; The BIOS loads the first 512 bytes to 0x7C00 and jumps here.

[org 0x7C00]
[bits 16]

; BIOS puts the boot drive number in DL. Save it before we clobber it.
mov [boot_drive], dl

; Set up segments and stack for BIOS calls
xor ax, ax
mov es, ax
mov ds, ax
mov ss, ax
mov sp, 0x7C00  ; Stack grows down from where we were loaded

; --- Print boot message ---
mov si, msg
call print_string

; --- Debug: Show drive number ---
mov al, [boot_drive]
add al, '0'
mov ah, 0x0E
int 0x10
mov al, ':'
int 0x10

; --- Load kernel from disk into 0x10000 ---
; Reset disk system first
mov ah, 0x00
mov dl, [boot_drive]
int 0x13

; Read 128 sectors (64KB) to 0x10000 — covers our ~47KB kernel
mov ax, 0x1000
mov es, ax
xor bx, bx          ; ES:BX = 0x1000:0x0000 = phys 0x10000
mov ah, 0x02
mov al, 128          ; 128 sectors = 64KB
mov ch, 0            ; Cylinder 0
mov cl, 2            ; Start at sector 2 (after boot sector)
mov dh, 0            ; Head 0
mov dl, [boot_drive]
int 0x13
jc disk_error

mov si, msg_ok
call print_string

; --- Set VBE video mode 1024x768x32 ---
; Get mode info for mode 0x118 into buffer at 0x500
mov ax, 0x0000
mov es, ax
mov di, 0x500       ; Store VBE mode info at phys 0x500
mov ax, 0x4F01      ; VBE: Get mode info
mov cx, 0x0118      ; Mode 0x118 = 1024x768x32
int 0x10
cmp ax, 0x004F
jne vbe_error

; Set the mode (bit 14 = use linear framebuffer)
mov ax, 0x4F02
mov bx, 0x4118      ; 0x4000 | 0x118 = linear FB + mode 0x118
int 0x10
cmp ax, 0x004F
jne vbe_error
jmp vbe_done

vbe_error:
    mov si, msg_vbe_err
    call print_string
    jmp $

vbe_done:

; --- Enable A20 line ---
in al, 0x92
or al, 2
out 0x92, al

; --- Load the GDT and switch to protected mode ---
cli
lgdt [gdt_descriptor]
mov eax, cr0
or eax, 1
mov cr0, eax

; --- Far jump into 32-bit code ---
jmp CODE_SEG:init_pm

; =====================
; 16-bit helpers
; =====================

print_string:
    lodsb
    cmp al, 0
    je .done
    mov ah, 0x0E
    int 0x10
    jmp print_string
.done:
    ret

disk_error:
    mov si, msg_err
    call print_string
    jmp $

; --- Data ---
boot_drive db 0          ; Saved boot drive number from BIOS
msg     db 'K_OS', 13, 10, 0
msg_ok  db ' Disk OK', 13, 10, 0
msg_err db ' Disk ERR', 13, 10, 0
msg_vbe_err db ' VBE ERR', 13, 10, 0

; --- GDT ---
%include "src/boot/gdt.asm"

; =====================
; 32-bit protected mode init (still in sector 1)
; =====================
[bits 32]

init_pm:
    ; Set up segment registers
    mov ax, DATA_SEG
    mov ds, ax
    mov ss, ax
    mov es, ax
    mov fs, ax
    mov gs, ax

    ; Set up stack
    mov ebp, 0x90000
    mov esp, ebp

    ; Jump to kernel loaded at 0x10000!
    jmp 0x10000

; --- Padding and boot signature ---
times 510 - ($ - $$) db 0
dw 0xAA55
