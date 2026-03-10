; kernel_entry.asm
;
; This is the very first code that runs when we jump to the kernel.
; Its only job: call main() in our C code.
; We need this because the linker doesn't know to start at main —
; it just starts at the beginning of the binary. So we put this
; at the beginning and it calls main for us.

[bits 32]
[extern main]       ; Tell NASM that 'main' is defined elsewhere (in kernel.c)

call main           ; Call our C kernel's main function
jmp $               ; If main ever returns, hang forever
