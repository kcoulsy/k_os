; boot.asm - k_os boot sector
; This is the first code that runs when the computer starts.
; The BIOS loads these 512 bytes to memory address 0x7C00 and jumps here.

[org 0x7C00]    ; Tell NASM our code is loaded at address 0x7C00
                ; so it calculates memory addresses correctly.

[bits 16]       ; We start in 16-bit "real mode" - this is how all x86 CPUs boot.
                ; It's a legacy from the original 8086 processor (1978!).

; --- Print "K_OS" using a loop ---
mov si, msg     ; SI = pointer to our string.
                ; SI is the "source index" register - commonly used for reading data.

print_loop:
    lodsb       ; Load byte at [SI] into AL, then increment SI.
                ; This is a shortcut for: mov al, [si] / inc si
    cmp al, 0   ; Is this the null terminator (end of string)?
    je done     ; If yes, jump to 'done'. (je = "jump if equal")
    mov ah, 0x0E ; BIOS teletype function (we set this each time since
                 ; int 0x10 might change AH).
    int 0x10    ; Print the character in AL.
    jmp print_loop ; Go back for the next character.

done:

; --- Hang forever ---
halt:
    hlt         ; Stop the CPU until the next interrupt.
    jmp halt    ; If an interrupt wakes us up, jump back and halt again.

; --- Data ---
msg db 'K_OS', 0  ; Our string, terminated with a zero byte (null terminator).
                   ; db = "define bytes" - this puts raw data into the binary.

; --- Padding and boot signature ---
; The boot sector MUST be exactly 512 bytes.
; The last 2 bytes MUST be 0xAA55 (the "boot signature").
; NASM's $ means "current address" and $$ means "start of section".
; So ($ - $$) is how many bytes we've used so far.
; We pad the rest with zeros.
times 510 - ($ - $$) db 0

; The magic number - BIOS checks for this to confirm it's a bootable disk.
dw 0xAA55
