; isr.asm - Interrupt Service Routine stubs
;
; When the CPU hits an exception, it jumps to one of these stubs.
; Each stub does:
;   1. Push a dummy error code if the CPU didn't push one
;      (some exceptions push an error code, others don't)
;   2. Push the interrupt number
;   3. Jump to the common handler
;
; The common handler saves all registers (pusha), passes a pointer
; to the register state to our C function isr_handler(), then
; restores everything and returns with iret.
;
; Why assembly? The CPU expects interrupt handlers at exact addresses
; with a very specific stack layout. We can't do that from C alone.
;
; Stack layout when we enter isr_common (top = lowest address):
;   [pusha registers]    <- pushed by us
;   [interrupt number]   <- pushed by us
;   [error code]         <- pushed by CPU or dummy 0 by us
;   [EIP]                <- pushed by CPU
;   [CS]                 <- pushed by CPU
;   [EFLAGS]             <- pushed by CPU

[bits 32]
[extern isr_handler]

; --- Exception stubs ---
; Exceptions that DON'T push an error code need a dummy 0.
; Exceptions that DO push one (8, 13, 14) just push the vector number.

; 0: Divide by zero — no error code
global isr0
isr0:
    push dword 0        ; dummy error code
    push dword 0        ; interrupt number
    jmp isr_common

; 6: Invalid opcode — no error code
global isr6
isr6:
    push dword 0        ; dummy error code
    push dword 6        ; interrupt number
    jmp isr_common

; 8: Double fault — CPU pushes error code (always 0)
global isr8
isr8:
    ; error code already on stack from CPU
    push dword 8        ; interrupt number
    jmp isr_common

; 13: General protection fault — CPU pushes error code
global isr13
isr13:
    ; error code already on stack from CPU
    push dword 13       ; interrupt number
    jmp isr_common

; 14: Page fault — CPU pushes error code
global isr14
isr14:
    ; error code already on stack from CPU
    push dword 14       ; interrupt number
    jmp isr_common

; --- Common handler ---
; All stubs jump here after pushing their interrupt number.
isr_common:
    pusha               ; Push EAX, ECX, EDX, EBX, ESP, EBP, ESI, EDI

    ; Pass pointer to the register struct on the stack.
    ; ESP now points at the registers_t struct.
    push esp            ; Argument: pointer to registers_t
    call isr_handler
    add esp, 4          ; Clean up the argument

    popa                ; Restore registers
    add esp, 8          ; Clean up int_no and err_code
    iret                ; Return from interrupt (pops EIP, CS, EFLAGS)
