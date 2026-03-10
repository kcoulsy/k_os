/*
 * syscall.c - System Call implementation
 *
 * Handles system calls from user-mode processes.
 * Each syscall validates arguments and performs the requested operation.
 */

#include "syscall.h"
#include "process.h"
#include "scheduler.h"
#include "timer.h"

/* External print function */
extern void print(const char *str, char color);
extern void print_hex(u32 value, char color);
extern void print_dec(u32 value, char color);

#define VGA_WHITE   0xF
#define VGA_GREEN   0xA
#define VGA_YELLOW  0xE
#define VGA_CYAN    0xB

/* User space address range */
#define USER_SPACE_START    0x00001000  /* Start above null page */
#define USER_SPACE_END      0xBFFFFFFF  /* End of user space (3GB) */

/* Check if address is valid user space */
int is_user_address(u32 addr) {
    return (addr >= USER_SPACE_START && addr < USER_SPACE_END);
}

/* Copy data from user space to kernel space */
int copy_from_user(void *kernel_dest, const void *user_src, u32 size) {
    u32 src = (u32)user_src;
    u32 dest = (u32)kernel_dest;
    
    /* Validate user source address */
    if (!is_user_address(src) || !is_user_address(src + size - 1)) {
        return -1;  /* Invalid address */
    }
    
    /* Copy byte by byte */
    for (u32 i = 0; i < size; i++) {
        ((u8 *)dest)[i] = ((const u8 *)src)[i];
    }
    
    return 0;
}

/* Copy data from kernel space to user space */
int copy_to_user(void *user_dest, const void *kernel_src, u32 size) {
    u32 dest = (u32)user_dest;
    u32 src = (u32)kernel_src;
    
    /* Validate user destination address */
    if (!is_user_address(dest) || !is_user_address(dest + size - 1)) {
        return -1;  /* Invalid address */
    }
    
    /* Copy byte by byte */
    for (u32 i = 0; i < size; i++) {
        ((u8 *)dest)[i] = ((const u8 *)src)[i];
    }
    
    return 0;
}

/* Syscall: exit - terminate the current process */
u32 sys_exit(u32 status) {
    print("[SYSCALL] exit(", VGA_CYAN);
    print_dec(status, VGA_YELLOW);
    print(") from PID ", VGA_CYAN);
    print_dec(current_process ? current_process->pid : 0, VGA_YELLOW);
    print("\n", VGA_WHITE);
    
    if (current_process) {
        process_destroy(current_process);
        current_process = NULL;
    }
    
    /* Yield to next process - we won't return */
    scheduler_yield();
    
    /* Should never reach here */
    while (1) {
        __asm__ volatile("hlt");
    }
    
    return 0;
}

/* Syscall: write - write to console (fd 0 = stdout) */
u32 sys_write(u32 fd, const char *buf, u32 count) {
    /* Only support stdout (fd=0) for now */
    if (fd != 0) {
        return (u32)-1;
    }
    
    /* Validate buffer */
    if (!buf || !is_user_address((u32)buf)) {
        return (u32)-1;
    }
    
    /* Limit output size */
    if (count > 1024) {
        count = 1024;
    }
    
    /* Print character by character from user buffer */
    for (u32 i = 0; i < count; i++) {
        char c;
        if (copy_from_user(&c, buf + i, 1) != 0) {
            return i;  /* Return bytes written so far */
        }
        
        /* Print single character */
        char str[2] = {c, '\0'};
        print(str, VGA_WHITE);
        
        if (c == '\0') {
            break;
        }
    }
    
    return count;
}

/* Syscall: getpid - get current process ID */
u32 sys_getpid(void) {
    if (current_process) {
        return current_process->pid;
    }
    return 0;
}

/* Syscall: yield - give up CPU */
u32 sys_yield(void) {
    scheduler_yield();
    return 0;
}

/* Syscall: getticks - get timer ticks */
u32 sys_getticks(void) {
    extern u32 timer_get_ticks(void);
    return timer_get_ticks();
}

/* Syscall dispatch table */
typedef u32 (*syscall_fn_t)(u32, u32, u32);

static syscall_fn_t syscall_table[MAX_SYSCALLS] = {
    (syscall_fn_t)sys_exit,      /* SYS_EXIT = 0 */
    (syscall_fn_t)sys_write,     /* SYS_WRITE = 1 */
    (syscall_fn_t)sys_getpid,    /* SYS_GETPID = 2 */
    (syscall_fn_t)sys_yield,     /* SYS_YIELD = 3 */
    (syscall_fn_t)sys_getticks,  /* SYS_GETTICKS = 4 */
};

/* Main syscall handler - called from assembly */
void syscall_handler(u32 eax, u32 ebx, u32 ecx, u32 edx) {
    u32 syscall_num = eax;
    
    /* Validate syscall number */
    if (syscall_num >= MAX_SYSCALLS) {
        print("[SYSCALL] Invalid syscall: ", 0x0C);
        print_dec(syscall_num, 0x0C);
        print("\n", VGA_WHITE);
        return;
    }
    
    /* Dispatch to syscall handler */
    syscall_fn_t fn = syscall_table[syscall_num];
    if (fn) {
        u32 ret = fn(ebx, ecx, edx);
        /* Return value should be placed in EAX by caller */
        /* The assembly stub will handle this */
    }
}

/* Initialize syscall subsystem */
void syscall_init(void) {
    print("Syscalls: initialized (", VGA_WHITE);
    print_dec(MAX_SYSCALLS, VGA_YELLOW);
    print(" syscalls)\n", VGA_WHITE);
}
