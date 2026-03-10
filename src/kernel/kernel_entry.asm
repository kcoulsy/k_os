; kernel_entry.asm
;
; First code that runs when we jump to the kernel.
; 1. Zeros BSS (uninitialized globals must start at 0)
; 2. Calls main() in kernel.c
; 3. Hangs forever if main returns

[bits 32]
[extern main]
[extern _bss_start]
[extern _bss_end]

; --- Zero the BSS section ---
mov edi, _bss_start
mov ecx, _bss_end
sub ecx, edi        ; ecx = number of bytes to zero
xor al, al
rep stosb           ; memset(bss_start, 0, bss_size)

; --- Call the kernel ---
call main
jmp $               ; Hang forever
