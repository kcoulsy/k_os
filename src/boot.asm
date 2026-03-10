; boot.asm - k_os boot sector
;
; when we first turn on the PC there is no os yet.
; the bios will do the bare minimum:
; - first first disk
; - reads first 512 bytes into 0x7C00
; - jumps to that address


[org 0x7C00]    ; Tell NASM our code is loaded at address 0x7C00
                ; so it calculates memory addresses correctly.

[bits 16]       ; We start in 16-bit "real mode" - this is how all x86 CPUs boot.
                ; It's a legacy from the original 8086 processor (1978!).

; --- Print msg using a loop ---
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

; --- Load kernel from disk ---
; BIOS int 0x13, function 0x02 = "Read sectors from disk"
; Think of the disk as a row of 512-byte blocks (sectors).
; Sector 1 = this bootloader. Sector 2+ = our kernel.
; We'll load it to memory address 0x1000 (our choice - just needs to be free).

mov ah, 0x02    ; BIOS function: read sectors
mov al, 1       ; Number of sectors to read (1 for now)
mov ch, 0       ; Cylinder 0 (disks are addressed by cylinder/head/sector)
mov cl, 2       ; Sector 2 (sector numbering starts at 1, not 0)
mov dh, 0       ; Head 0
mov dl, 0x80    ; Drive number. 0x80 = first hard disk.
                ; (0x00 would be first floppy)
mov bx, 0x1000  ; Where in memory to put the data.
                ; ES:BX = destination. ES defaults to 0, so this means address 0x1000.
int 0x13        ; Call BIOS disk interrupt!

; --- Check if the read worked ---
jc disk_error   ; CF (carry flag) is set by BIOS if the read failed.
                ; jc = "jump if carry"

; Verify we got the right data by checking for our magic bytes at 0x1000
cmp word [0x1000], 0xCAFE  ; Did we load what we expected?
jne disk_error              ; If not, something went wrong.

; Success! Print OK
mov si, msg_ok
jmp print_msg

disk_error:
    mov si, msg_err

print_msg:
    lodsb
    cmp al, 0
    je halt
    mov ah, 0x0E
    int 0x10
    jmp print_msg

; --- Hang forever ---
halt:
    hlt         ; Stop the CPU until the next interrupt.
    jmp halt    ; If an interrupt wakes us up, jump back and halt again.

; --- Data ---
msg    db 'K_OS', 13, 10, 0  ; 13, 10 = carriage return + newline
msg_ok  db ' Disk OK', 13, 10, 0
msg_err db ' Disk ERR', 13, 10, 0

; --- Padding and boot signature ---
times 510 - ($ - $$) db 0
dw 0xAA55

; ===========================================================
; SECTOR 2 - This is what the bootloader loads from disk.
; It lives right after the 512-byte boot sector in the file.
; ===========================================================
dw 0xCAFE       ; Magic number so we can verify the read worked.
                ; Later this will be replaced with actual kernel code.
times 512 - 2 db 0  ; Pad sector 2 to a full 512 bytes (minus the 2 we used).
