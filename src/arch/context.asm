; context.asm - Low-level context switching routines
;
; These assembly functions handle the actual saving and restoring
; of CPU registers during a context switch.
;
; Key operations:
;   - context_switch: Save current process, switch to new one
;   - context_load:   Load a process's context (for first run)
;   - get_esp:        Get current stack pointer
;   - set_esp:        Set stack pointer (used for stack switch)

[bits 32]

; Export symbols for C code
global context_switch
global context_load
global get_esp
global set_esp

; External data from process.c
extern current_process

; =============================================
; context_switch - Perform a context switch
;
; This function is called from the scheduler to switch from the
; current process to the next one. It:
;   1. Saves current process's registers to its context structure
;   2. Updates current_process pointer
;   3. Restores next process's registers from its context
;
; C prototype: void context_switch(process_t *next_proc);
; Parameter: next_proc = pointer to process to switch to (on stack)
;
; IMPORTANT: This must be called with interrupts disabled!
; =============================================

context_switch:
    ; At this point, we have:
    ;   [esp]     = return address
    ;   [esp+4]   = next_proc parameter
    
    ; Step 1: Save current context
    ; Get pointer to current_process structure
    mov eax, [current_process]
    test eax, eax
    jz .no_current          ; If no current process, skip save
    
    ; Save general purpose registers
    ; The context structure is at offset 8 in process_t
    ; (pid=0, state=4, context=8)
    mov edi, [eax + 8 + 0]   ; edi offset in context_t
    mov esi, [eax + 8 + 4]   ; esi offset
    mov ebp, [eax + 8 + 8]   ; ebp offset
    mov ebx, [eax + 8 + 16]  ; ebx offset  
    mov edx, [eax + 8 + 20]  ; edx offset
    mov ecx, [eax + 8 + 24]  ; ecx offset
    
    ; Save ESP (after pusha, it's at specific location)
    ; We need to save the ESP value before the interrupt
    mov ecx, esp
    add ecx, 8              ; Skip return address and next_proc
    mov [eax + 8 + 12], ecx ; Save ESP
    
    ; Save segment registers
    mov [eax + 8 + 40], ds
    mov [eax + 8 + 44], es
    mov [eax + 8 + 48], fs
    mov [eax + 8 + 52], gs
    
    ; Note: EIP, CS, EFLAGS are saved by the CPU on interrupt entry
    ; and restored by iret. We don't manually save them here because
    ; this function is called from C, not from an interrupt handler.
    ; The scheduler handles saving those separately.
    
.no_current:
    ; Step 2: Load new process context
    mov eax, [esp + 4]      ; Get next_proc parameter
    mov [current_process], eax
    
    ; Load general purpose registers
    mov edi, [eax + 8 + 0]
    mov esi, [eax + 8 + 4]
    mov ebp, [eax + 8 + 8]
    mov ebx, [eax + 8 + 16]
    mov edx, [eax + 8 + 20]
    mov ecx, [eax + 8 + 24]
    mov esi, [eax + 8 + 28] ; eax value to restore
    
    ; Load stack pointer
    mov esp, [eax + 8 + 12]
    
    ; Load segment registers
    mov ds, [eax + 8 + 40]
    mov es, [eax + 8 + 44]
    mov fs, [eax + 8 + 48]
    mov gs, [eax + 8 + 52]
    
    ; Put saved eax into eax
    mov eax, esi
    
    ret

; =============================================
; context_load - Load a process context for first execution
;
; This is used when starting a process for the first time.
; It sets up the stack and jumps to the entry point.
;
; C prototype: void context_load(process_t *proc);
; =============================================

context_load:
    ; Get process pointer
    mov eax, [esp + 4]
    mov [current_process], eax
    
    ; Load stack pointer
    mov esp, [eax + 8 + 12]  ; context.esp (stack_top)
    
    ; Clear registers for fresh start
    xor eax, eax
    xor ebx, ebx
    xor ecx, ecx
    xor edx, edx
    xor esi, esi
    xor edi, edi
    xor ebp, ebp
    
    ; Get entry point - we stored it in context.eip
    mov eax, [current_process]
    mov ebx, [eax + 8 + 56]  ; context.eip
    
    ; Push entry point as return address
    push ebx
    
    ; Clear eax and return (which jumps to entry point)
    xor eax, eax
    ret

; =============================================
; get_esp - Get current stack pointer
;
; C prototype: u32 get_esp(void);
; Returns: current ESP value
; =============================================

get_esp:
    mov eax, esp
    add eax, 4              ; Account for return address
    ret

; =============================================
; set_esp - Set stack pointer
;
; C prototype: void set_esp(u32 new_esp);
; Parameter: new stack pointer value
; =============================================

set_esp:
    mov eax, [esp + 4]      ; Get parameter
    mov esp, eax            ; Set new ESP
    ret

; =============================================
; enter_user_mode - Switch from Ring 0 to Ring 3
;
; This function uses iret to transition from kernel mode to user mode.
; The iret instruction expects the following on the stack:
;   SS, ESP, EFLAGS, CS, EIP
;
; C prototype: void enter_user_mode(u32 user_eip, u32 user_esp);
; Parameters:
;   user_eip = entry point address in user space
;   user_esp = user stack pointer
; =============================================

global enter_user_mode
enter_user_mode:
    ; Get parameters from stack
    mov eax, [esp + 4]      ; user_eip
    mov ebx, [esp + 8]      ; user_esp

    ; Set up segments for user mode (Ring 3)
    ; User data segment = 0x20, with RPL = 3
    mov cx, 0x20 | 0x03
    mov ds, cx
    mov es, cx
    mov fs, cx
    mov gs, cx

    ; Push user stack segment (SS) with RPL=3
    push dword (0x20 | 0x03)

    ; Push user stack pointer (ESP)
    push ebx

    ; Push EFLAGS with interrupts enabled (IF bit = 1)
    ; EFLAGS = 0x202 (IF=1, reserved bit 1=1)
    push dword 0x202

    ; Push user code segment (CS) with RPL=3
    ; User code segment = 0x18
    push dword (0x18 | 0x03)

    ; Push user entry point (EIP)
    push eax

    ; Clear registers for clean user environment
    xor eax, eax
    xor ebx, ebx
    xor ecx, ecx
    xor edx, edx
    xor esi, esi
    xor edi, edi
    xor ebp, ebp

    ; Perform the privilege transition!
    ; This pops: EIP, CS, EFLAGS, ESP, SS
    ; And enters Ring 3 at the specified entry point
    iret

; =============================================
; tss_flush - Load TSS selector into TR register
;
; This must be called after setting up the TSS descriptor in GDT.
; The TSS selector is 0x28 (5th entry in GDT).
; =============================================

global tss_flush
tss_flush:
    ; Load TSS selector (0x28) into TR register
    mov ax, 0x28
    ltr ax
    ret
