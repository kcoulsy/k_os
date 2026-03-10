/*
 * user_tasks.c - User-mode task implementations
 *
 * IMPORTANT: User code must run at USER_CODE_START (0x00100000).
 * The functions here are just ENTRY POINTS that the kernel calls.
 * The actual user code must be mapped/copied to user space.
 *
 * For Phase 8, we create minimal user programs that demonstrate:
 * 1. Ring 3 execution
 * 2. System calls via int 0x80
 * 3. User-kernel isolation
 */

#include "types.h"
#include "process.h"
#include "paging.h"
#include "pmm.h"
#include "syscall.h"

/* External print function */
extern void print(const char *str, char color);
extern void print_hex(u32 value, char color);

#define VGA_WHITE   0xF
#define VGA_GREEN   0xA
#define VGA_CYAN    0xB

/*
 * Minimal user program - just does a syscall and loops
 * This is the ACTUAL CODE that will run in user mode at 0x00100000
 * 
 * User program assembly (will be placed at 0x00100000):
 *   mov eax, 1        ; SYS_WRITE
 *   mov ebx, 0        ; fd = stdout
 *   mov ecx, msg      ; message pointer
 *   mov edx, msg_len  ; message length
 *   int 0x80          ; syscall
 *   jmp $             ; loop forever
 * 
 * Total: ~20 bytes
 */

/* Simple user program that prints and loops */
static u8 user_program_simple[] = {
    /* mov eax, 1 */
    0xB8, 0x01, 0x00, 0x00, 0x00,
    /* mov ebx, 0 */
    0xBB, 0x00, 0x00, 0x00, 0x00,
    /* mov ecx, 0x00100020 (message at offset 0x20) */
    0xB9, 0x20, 0x00, 0x10, 0x00,
    /* mov edx, 14 (message length) */
    0xBA, 0x0E, 0x00, 0x00, 0x00,
    /* int 0x80 */
    0xCD, 0x80,
    /* jmp $ (loop forever at offset 0x12) */
    0xEB, 0xFE,
    /* Padding to offset 0x20 */
    0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90,
    0x90, 0x90, 0x90, 0x90, 0x90, 0x90,
    /* Message at offset 0x20: "Hello from R3\n" */
    'H', 'e', 'l', 'l', 'o', ' ', 'f', 'r', 'o', 'm', ' ', 'R', '3', '\n'
};

/* User program that prints 'A' repeatedly */
static u8 user_program_a[] = {
    /* .loop: */
    /* mov eax, 1 */
    0xB8, 0x01, 0x00, 0x00, 0x00,
    /* mov ebx, 0 */
    0xBB, 0x00, 0x00, 0x00, 0x00,
    /* mov ecx, char_a (0x00100040) */
    0xB9, 0x40, 0x00, 0x10, 0x00,
    /* mov edx, 1 */
    0xBA, 0x01, 0x00, 0x00, 0x00,
    /* int 0x80 */
    0xCD, 0x80,
    /* Delay loop */
    /* mov ecx, 1000000 */
    0xB9, 0x40, 0x42, 0x0F, 0x00,
    /* .delay: dec ecx */
    0x49,
    /* jnz .delay */
    0x75, 0xFD,
    /* Yield: mov eax, 3; int 0x80 */
    0xB8, 0x03, 0x00, 0x00, 0x00,
    0xCD, 0x80,
    /* jmp .loop */
    0xEB, 0xD8,
    /* Padding to 0x40 */
    0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90,
    0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90,
    0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90,
    0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90,
    /* Character at 0x40 */
    'A'
};

/* User program that prints 'B' repeatedly */
static u8 user_program_b[] = {
    /* mov eax, 1 */
    0xB8, 0x01, 0x00, 0x00, 0x00,
    /* mov ebx, 0 */
    0xBB, 0x00, 0x00, 0x00, 0x00,
    /* mov ecx, char_b (0x00100040) */
    0xB9, 0x40, 0x00, 0x10, 0x00,
    /* mov edx, 1 */
    0xBA, 0x01, 0x00, 0x00, 0x00,
    /* int 0x80 */
    0xCD, 0x80,
    /* Delay */
    0xB9, 0x40, 0x42, 0x0F, 0x00,
    0x49,
    0x75, 0xFD,
    /* Yield */
    0xB8, 0x03, 0x00, 0x00, 0x00,
    0xCD, 0x80,
    /* jmp .loop */
    0xEB, 0xD8,
    /* Padding */
    0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90,
    0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90,
    0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90,
    0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90,
    /* Character */
    'B'
};

/* User program that exits after 3 iterations */
static u8 user_program_exit[] = {
    /* xor ecx, ecx (counter = 0) */
    0x31, 0xC9,
    /* .loop: */
    /* cmp ecx, 3 */
    0x83, 0xF9, 0x03,
    /* jge .exit */
    0x7D, 0x12,
    /* Print iteration */
    0xB8, 0x01, 0x00, 0x00, 0x00,
    0xBB, 0x00, 0x00, 0x00, 0x00,
    0xB9, 0x40, 0x00, 0x10, 0x00,
    0xBA, 0x01, 0x00, 0x00, 0x00,
    0xCD, 0x80,
    /* inc ecx */
    0x41,
    /* Yield */
    0xB8, 0x03, 0x00, 0x00, 0x00,
    0xCD, 0x80,
    /* jmp .loop */
    0xEB, 0xE4,
    /* .exit: mov eax, 0; mov ebx, 42; int 0x80 */
    0xB8, 0x00, 0x00, 0x00, 0x00,
    0xBB, 0x2A, 0x00, 0x00, 0x00,
    0xCD, 0x80,
    /* Padding */
    0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90,
    0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90,
    0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90,
    0x90, 0x90, 0x90, 0x90, 0x90, 0x90,
    /* Message */
    '*'
};

/* Copy user program to user space and create process */
process_t *create_user_process(const char *name, u8 *program, u32 program_size) {
    u32 code_phys;
    process_t *proc;
    
    /* Allocate physical page for user code */
    code_phys = pmm_alloc();
    if (!code_phys) {
        print("ERROR: Failed to allocate user code page\n", 0x0C);
        return NULL;
    }
    
    /* Copy program to physical page */
    u8 *code_virt = (u8 *)(code_phys + KERNEL_VIRTUAL_BASE);
    for (u32 i = 0; i < program_size && i < 4096; i++) {
        code_virt[i] = program[i];
    }
    
    /* Map to user address space */
    if (paging_map_page(USER_CODE_START, code_phys, PAGE_PRESENT | PAGE_USER | PAGE_RW) != 0) {
        print("ERROR: Failed to map user code\n", 0x0C);
        pmm_free(code_phys);
        return NULL;
    }
    
    /* Create user process */
    proc = process_create_user(name, (void (*)(void))USER_CODE_START);
    if (!proc) {
        print("ERROR: Failed to create user process\n", 0x0C);
        paging_unmap_page(USER_CODE_START);
        pmm_free(code_phys);
        return NULL;
    }
    
    return proc;
}

/* Create user task A */
process_t *user_task_a_main(void) {
    return create_user_process("user_a", user_program_a, sizeof(user_program_a));
}

/* Create user task B */
process_t *user_task_b_main(void) {
    return create_user_process("user_b", user_program_b, sizeof(user_program_b));
}

/* Create test exit task */
process_t *user_test_exit(void) {
    return create_user_process("test_exit", user_program_exit, sizeof(user_program_exit));
}

/* Initialize user tasks - called from kernel.c */
void user_tasks_init(void) {
    print("User tasks: initialized\n", VGA_WHITE);
    
    /* Create the user processes */
    if (!user_task_a_main()) {
        print("  Failed to create user task A\n", 0x0C);
    }
    if (!user_task_b_main()) {
        print("  Failed to create user task B\n", 0x0C);
    }
    if (!user_test_exit()) {
        print("  Failed to create test exit task\n", 0x0C);
    }
}
