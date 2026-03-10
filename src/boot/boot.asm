; boot.asm - k_os boot sector
;
; When we turn on the PC there is no OS yet.
; The BIOS loads the first 512 bytes to 0x7C00 and jumps here.

[org 0x7C00]
[bits 16]

; BIOS puts the boot drive number in DL. Save it before we clobber it.
mov [boot_drive], dl

; Set up segments for BIOS calls
xor ax, ax
mov es, ax
mov ds, ax

; --- Print boot message ---
mov si, msg
call print_string

; --- Load kernel from disk into 0x1000 ---
mov ah, 0x02    ; BIOS function: read sectors
mov al, 3       ; Read 3 sectors (1.5KB — increase as kernel grows)
mov ch, 0       ; Cylinder 0
mov cl, 2       ; Start at sector 2 (right after this boot sector)
mov dh, 0       ; Head 0
mov dl, [boot_drive] ; Use the drive BIOS booted us from
mov bx, 0x1000  ; Load kernel to ES:BX = 0x0000:0x1000
int 0x13
jc disk_error

mov si, msg_ok
call print_string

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
boot_drive db 0     ; Saved boot drive number from BIOS
msg     db 'K_OS', 13, 10, 0
msg_ok  db ' Disk OK', 13, 10, 0
msg_err db ' Disk ERR', 13, 10, 0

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

    ; Jump to kernel loaded at 0x1000!
    jmp 0x1000

; --- Padding and boot signature ---
times 510 - ($ - $$) db 0
dw 0xAA55
