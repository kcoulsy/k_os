; isr.asm - Interrupt Service Routine stubs
;
; Two kinds of stubs here:
;   1. CPU exception stubs (vectors 0-14) — call isr_handler
;   2. Hardware IRQ stubs (vectors 32-47) — call irq_handler
;
; Both save all registers, call the C handler, restore, and iret.
; The difference is which C function they call and that IRQs
; never have CPU-pushed error codes.

[bits 32]
[extern isr_handler]
[extern irq_handler]

; =============================================
; CPU Exception stubs (vectors 0-31)
; =============================================

; Exceptions WITHOUT an error code push a dummy 0
; Exceptions WITH an error code (8, 13, 14) don't

; 0: Divide by zero
global isr0
isr0:
    push dword 0        ; dummy error code
    push dword 0        ; interrupt number
    jmp isr_common

; 6: Invalid opcode
global isr6
isr6:
    push dword 0
    push dword 6
    jmp isr_common

; 8: Double fault (has error code)
global isr8
isr8:
    push dword 8
    jmp isr_common

; 13: General protection fault (has error code)
global isr13
isr13:
    push dword 13
    jmp isr_common

; 14: Page fault (has error code)
global isr14
isr14:
    push dword 14
    jmp isr_common

; Common handler for CPU exceptions
isr_common:
    pusha
    push esp
    call isr_handler
    add esp, 4
    popa
    add esp, 8          ; clean up int_no + err_code
    iret

; =============================================
; System Call handler (vector 0x80)
; =============================================
; User-mode programs use "int 0x80" to invoke system calls.
; Arguments: EAX=syscall#, EBX=arg1, ECX=arg2, EDX=arg3
; Return value in EAX

[extern syscall_handler]

global syscall128
syscall128:
    ; CPU automatically pushed: SS, ESP, EFLAGS, CS, EIP (if from Ring 3)
    ; CPU automatically pushed: EFLAGS, CS, EIP (if from Ring 0)
    
    ; Save all registers (pusha order: eax, ecx, edx, ebx, esp, ebp, esi, edi)
    pusha
    
    ; Save segment registers
    push ds
    push es
    push fs
    push gs
    
    ; Load kernel data segment
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    
    ; Push syscall arguments in reverse order
    push edx        ; arg3
    push ecx        ; arg2
    push ebx        ; arg1
    push eax        ; syscall number
    
    ; Call C syscall handler
    call syscall_handler
    
    ; Clean up arguments
    add esp, 16
    
    ; Restore segment registers
    pop gs
    pop fs
    pop es
    pop ds
    
    ; Restore registers
    popa
    
    ; Return from interrupt
    iret

; =============================================
; Hardware IRQ stubs (vectors 32-47)
; =============================================
; IRQs never push an error code. We push a dummy 0 and the IRQ number.
; The C irq_handler gets the IRQ number (0-15), not the vector (32-47).

; IRQ 0: Timer (vector 32)
global irq0
irq0:
    push dword 0        ; dummy error code
    push dword 0        ; IRQ number
    jmp irq_common

; IRQ 1: Keyboard (vector 33)
global irq1
irq1:
    push dword 0
    push dword 1
    jmp irq_common

; IRQ 2: Cascade (vector 34) — never actually fires, PIC internal
global irq2
irq2:
    push dword 0
    push dword 2
    jmp irq_common

; IRQ 3-7 and 8-15 stubs (we may not use all of these yet,
; but having them avoids triple faults if a spurious IRQ fires)
%assign i 3
%rep 13
global irq%+i
irq%+i:
    push dword 0
    push dword i
    jmp irq_common
%assign i i+1
%endrep

; Common handler for hardware IRQs
irq_common:
    pusha
    push esp
    call irq_handler
    add esp, 4
    popa
    add esp, 8          ; clean up irq_no + dummy error code
    iret
