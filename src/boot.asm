; boot.asm - k_os boot sector
;
; When we turn on the PC there is no OS yet.
; The BIOS loads the first 512 bytes to 0x7C00 and jumps here.

[org 0x7C00]
[bits 16]

; --- Print boot message ---
mov si, msg
call print_string

; --- Load kernel from disk into 0x1000 ---
mov ah, 0x02    ; BIOS function: read sectors
mov al, 1       ; Read 1 sector (we'll increase this when kernel grows)
mov ch, 0       ; Cylinder 0
mov cl, 2       ; Start at sector 2 (right after this boot sector)
mov dh, 0       ; Head 0
mov dl, 0x80    ; First hard disk
mov bx, 0x7E00  ; Load right after bootloader (0x7C00 + 512 = 0x7E00)
                ; This way NASM's addresses match where the code actually is.
int 0x13
jc disk_error

mov si, msg_ok
call print_string

; --- Enable A20 line ---
; Address line 20 is disabled by default (1981 backwards compat).
; Without it, we can't access memory above 1MB properly.
in al, 0x92     ; Read from port 0x92
or al, 2        ; Set bit 1 (A20 enable)
out 0x92, al    ; Write it back

; --- Load the GDT and switch to protected mode ---
cli                     ; Disable interrupts — BIOS interrupts won't work
                        ; in protected mode, and we don't want them firing
                        ; during the switch.
lgdt [gdt_descriptor]   ; Tell the CPU where our GDT is.
mov eax, cr0            ; Read control register 0
or eax, 1              ; Set bit 0 (Protection Enable)
mov cr0, eax            ; Write it back — we're in protected mode now!

; --- Far jump to 32-bit code ---
; This jump does two things:
; 1. Sets CS (code segment) to our GDT code segment (0x08)
; 2. Flushes the CPU pipeline so it fetches 32-bit instructions
jmp CODE_SEG:init_pm

; =====================
; 16-bit helper routines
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
    jmp $           ; Hang (jmp $ = jump to current address = infinite loop)

; --- Data ---
msg     db 'K_OS', 13, 10, 0
msg_ok  db ' Disk OK', 13, 10, 0
msg_err db ' Disk ERR', 13, 10, 0

; --- GDT (included inline) ---
%include "src/gdt.asm"

; --- Padding and boot signature ---
times 510 - ($ - $$) db 0
dw 0xAA55

; ===========================================================
; SECTOR 2+: 32-BIT PROTECTED MODE CODE
; ===========================================================
[bits 32]

init_pm:
    ; Set all data segment registers to point at GDT data segment
    mov ax, DATA_SEG
    mov ds, ax
    mov ss, ax
    mov es, ax
    mov fs, ax
    mov gs, ax

    ; Set up the stack at 0x90000 (plenty of room, grows downward)
    mov ebp, 0x90000
    mov esp, ebp

    ; --- Write to VGA text buffer to prove 32-bit mode works ---
    ; No more BIOS! We write directly to video memory at 0xB8000.
    ; Each character = 2 bytes: [ASCII] [color]
    ; Color 0x0A = bright green on black
    mov esi, pm_msg         ; Source string
    mov edi, 0xB8000        ; VGA buffer (top-left of screen)
    mov ah, 0x0A            ; Color: bright green
.loop:
    lodsb                   ; Load next char from [esi] into al
    cmp al, 0
    je .done
    mov [edi], ax           ; Write char (al) + color (ah) to video memory
    add edi, 2              ; Advance 2 bytes in video buffer
    jmp .loop
.done:

    jmp $                   ; Hang — later we'll jump to the C kernel here

pm_msg db '32-bit protected mode!', 0

; Pad sector 2 to full 512 bytes
times 1024 - ($ - $$) db 0
