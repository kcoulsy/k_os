; user_program.asm - User-mode program code
;
; These functions are assembled and linked to run at user-space addresses.
; They use system calls (int 0x80) to interact with the kernel.

[bits 32]
[org 0x00100000]  ; User code starts at 1MB

; Syscall numbers
%define SYS_EXIT        0
%define SYS_WRITE       1
%define SYS_GETPID      2
%define SYS_YIELD       3
%define SYS_GETTICKS    4

section .text

; =============================================
; User Task A - Prints 'A' characters
; =============================================
global user_task_a_main
user_task_a_main:
    push ebx
    push ecx
    push edx
    
    ; Print startup message
    mov eax, SYS_WRITE
    mov ebx, 0
    mov ecx, msg_a_start
    mov edx, msg_a_start_len
    int 0x80
    
    xor ecx, ecx        ; count = 0
    
.loop:
    ; Print 'A'
    mov eax, SYS_WRITE
    mov ebx, 0
    mov ecx, char_a
    mov edx, 1
    int 0x80
    
    ; Increment count
    inc ecx
    
    ; Check if count % 50 == 0
    mov eax, ecx
    xor edx, edx
    mov ebx, 50
    div ebx
    test edx, edx
    jnz .no_print_count
    
    ; Print newline and count (simplified - just print parens)
    mov eax, SYS_WRITE
    mov ebx, 0
    mov ecx, parens
    mov edx, 3
    int 0x80
    
.no_print_count:
    ; Delay
    mov edx, 1000000
.delay:
    dec edx
    jnz .delay
    
    ; Yield
    mov eax, SYS_YIELD
    int 0x80
    
    jmp .loop
    
    pop edx
    pop ecx
    pop ebx
    ret

; =============================================
; User Task B - Prints 'B' characters
; =============================================
global user_task_b_main
user_task_b_main:
    push ebx
    push ecx
    push edx
    
    ; Print startup message
    mov eax, SYS_WRITE
    mov ebx, 0
    mov ecx, msg_b_start
    mov edx, msg_b_start_len
    int 0x80
    
    xor ecx, ecx        ; count = 0
    
.loop:
    ; Print 'B'
    mov eax, SYS_WRITE
    mov ebx, 0
    mov ecx, char_b
    mov edx, 1
    int 0x80
    
    ; Increment count
    inc ecx
    
    ; Check if count % 50 == 0
    mov eax, ecx
    xor edx, edx
    mov ebx, 50
    div ebx
    test edx, edx
    jnz .no_print_count
    
    ; Print newline and parens
    mov eax, SYS_WRITE
    mov ebx, 0
    mov ecx, parens
    mov edx, 3
    int 0x80
    
.no_print_count:
    ; Delay
    mov edx, 1000000
.delay:
    dec edx
    jnz .delay
    
    ; Yield
    mov eax, SYS_YIELD
    int 0x80
    
    jmp .loop
    
    pop edx
    pop ecx
    pop ebx
    ret

; =============================================
; User Test Exit - Exits after 3 iterations
; =============================================
global user_test_exit
user_test_exit:
    push ebx
    push ecx
    push edx
    
    ; Print startup message
    mov eax, SYS_WRITE
    mov ebx, 0
    mov ecx, msg_test_start
    mov edx, msg_test_start_len
    int 0x80
    
    mov ecx, 3          ; 3 iterations
    
.loop:
    test ecx, ecx
    jz .exit
    
    ; Print iteration number (simplified)
    mov eax, SYS_WRITE
    mov ebx, 0
    mov ecx, msg_iter
    mov edx, msg_iter_len
    int 0x80
    
    ; Delay
    mov edx, 500000
.delay:
    dec edx
    jnz .delay
    
    ; Yield
    mov eax, SYS_YIELD
    int 0x80
    
    dec ecx
    jmp .loop
    
.exit:
    ; Print exit message
    mov eax, SYS_WRITE
    mov ebx, 0
    mov ecx, msg_exiting
    mov edx, msg_exiting_len
    int 0x80
    
    ; Exit with code 42
    mov eax, SYS_EXIT
    mov ebx, 42
    int 0x80
    
    ; Should never reach here
    jmp $
    
    pop edx
    pop ecx
    pop ebx
    ret

section .data

char_a:         db 'A'
char_b:         db 'B'
parens:         db "()\n"

msg_a_start:    db 10, "[User Task A] Starting in Ring 3!", 10
msg_a_start_len: equ $ - msg_a_start

msg_b_start:    db 10, "[User Task B] Starting in Ring 3!", 10
msg_b_start_len: equ $ - msg_b_start

msg_test_start: db 10, "[User Test] Starting, will exit after 3 iterations", 10
msg_test_start_len: equ $ - msg_test_start

msg_iter:       db "Iter ", 0
msg_iter_len:   equ $ - msg_iter

msg_exiting:    db "[User Test] Exiting with code 42", 10
msg_exiting_len: equ $ - msg_exiting
