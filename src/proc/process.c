/*
 * process.c - Process management implementation
 *
 * Handles creation and management of processes for cooperative
 * multitasking. Each process is a function that runs until it
 * voluntarily yields.
 */

#include "process.h"
#include "pmm.h"
#include "scheduler.h"
#include "paging.h"
#include "tss.h"
#include "vfs.h"
#include "elf.h"
#include "console.h"

#define VGA_WHITE   0xF
#define VGA_GREEN   0xA
#define VGA_YELLOW  0xE

/* Global process state */
process_t *current_process = NULL;
process_t *idle_process = NULL;
process_t process_table[MAX_PROCESSES];
u32 next_pid = 1;

/* Idle process - runs when nothing else is ready */
void process_idle(void) {
    while (1) {
        __asm__ volatile("hlt");
    }
}

/* Initialize process subsystem */
void process_init(void) {
    int i;
    
    /* Clear process table */
    for (i = 0; i < MAX_PROCESSES; i++) {
        process_table[i].pid = 0;
        process_table[i].state = PROC_STATE_ZOMBIE;
        process_table[i].flags = 0;
        process_table[i].stack = NULL;
        process_table[i].stack_top = 0;
        process_table[i].user_stack = NULL;
        process_table[i].user_stack_top = 0;
        process_table[i].next = NULL;
        process_table[i].prev = NULL;
        process_table[i].name = NULL;
        process_table[i].ticks = 0;
    }
    
    next_pid = 1;
    current_process = NULL;
    idle_process = NULL;
    
    console_print("Process: subsystem initialized (max=", VGA_WHITE);
    console_print_dec(MAX_PROCESSES, VGA_YELLOW);
    console_print(")\n", VGA_WHITE);
}

/* Find a free slot in the process table */
static process_t *process_find_free(void) {
    int i;
    for (i = 0; i < MAX_PROCESSES; i++) {
        if (process_table[i].pid == 0 && process_table[i].state == PROC_STATE_ZOMBIE) {
            return &process_table[i];
        }
    }
    return NULL;
}

/* Create a new process */
process_t *process_create(const char *name, void (*entry_point)(void)) {
    process_t *proc;
    u32 stack_phys;
    
    if (!entry_point) {
        console_print("Process: ERROR - null entry point\n", 0x0C);
        return NULL;
    }
    
    /* Find free process slot */
    proc = process_find_free();
    if (!proc) {
        console_print("Process: ERROR - no free slots\n", 0x0C);
        return NULL;
    }
    
    /* Allocate kernel stack */
    stack_phys = pmm_alloc();
    if (!stack_phys) {
        console_print("Process: ERROR - stack allocation failed\n", 0x0C);
        return NULL;
    }
    
    /* Initialize process structure */
    proc->pid = next_pid++;
    proc->state = PROC_STATE_READY;
    proc->stack = (u8 *)stack_phys;
    proc->stack_top = stack_phys + PROC_STACK_SIZE;
    proc->name = name ? name : "unknown";
    proc->ticks = 0;
    proc->next = NULL;
    proc->prev = NULL;
    proc->context.eip = (u32)entry_point;
    
    /* Add to scheduler */
    scheduler_add(proc);
    
    console_print("Process: created PID ", VGA_WHITE);
    console_print_dec(proc->pid, VGA_YELLOW);
    console_print(" '", VGA_WHITE);
    console_print(proc->name, VGA_GREEN);
    console_print("' entry=0x", VGA_WHITE);
    console_print_hex((u32)entry_point, VGA_YELLOW);
    console_print(" [kernel]\n", VGA_WHITE);
    
    return proc;
}

/* Assembly function to enter user mode */
extern void enter_user_mode(u32 user_eip, u32 user_esp);

/* Create a new user-mode process (runs in Ring 3) */
process_t *process_create_user(const char *name, void (*entry_point)(void)) {
    process_t *proc;
    u32 kernel_stack_phys;
    u32 user_stack_phys;
    
    if (!entry_point) {
        console_print("Process: ERROR - null entry point\n", 0x0C);
        return NULL;
    }
    
    /* Find free process slot */
    proc = process_find_free();
    if (!proc) {
        console_print("Process: ERROR - no free slots\n", 0x0C);
        return NULL;
    }
    
    /* Allocate kernel stack */
    kernel_stack_phys = pmm_alloc();
    if (!kernel_stack_phys) {
        console_print("Process: ERROR - kernel stack allocation failed\n", 0x0C);
        return NULL;
    }
    
    /* Allocate user stack */
    user_stack_phys = pmm_alloc();
    if (!user_stack_phys) {
        console_print("Process: ERROR - user stack allocation failed\n", 0x0C);
        pmm_free(kernel_stack_phys);
        return NULL;
    }
    
    /* Map user stack to user virtual address space */
    u32 user_stack_virt = USER_STACK_TOP - PROC_USER_STACK_SIZE;
    if (paging_map_page(user_stack_virt, user_stack_phys, PAGE_PRESENT | PAGE_RW | PAGE_USER) != 0) {
        console_print("Process: ERROR - user stack mapping failed\n", 0x0C);
        pmm_free(kernel_stack_phys);
        pmm_free(user_stack_phys);
        return NULL;
    }
    
    /* Initialize process structure */
    proc->pid = next_pid++;
    proc->state = PROC_STATE_READY;
    proc->flags = PROC_FLAG_USER;
    
    /* Kernel stack for syscalls/interrupts */
    proc->stack = (u8 *)kernel_stack_phys;
    proc->stack_top = kernel_stack_phys + PROC_STACK_SIZE;
    
    /* User stack for normal execution */
    proc->user_stack = (u8 *)user_stack_phys;
    proc->user_stack_top = user_stack_virt + PROC_USER_STACK_SIZE;
    
    proc->name = name ? name : "unknown";
    proc->ticks = 0;
    proc->next = NULL;
    proc->prev = NULL;
    
    /* Set up initial context for user mode
     * The context will be loaded by enter_user_mode()
     */
    proc->context.eip = (u32)entry_point;
    proc->context.esp = proc->user_stack_top;
    proc->context.cs = 0x18 | 0x03;    /* User code segment with RPL=3 */
    proc->context.ds = 0x20 | 0x03;    /* User data segment with RPL=3 */
    proc->context.es = 0x20 | 0x03;
    proc->context.fs = 0x20 | 0x03;
    proc->context.gs = 0x20 | 0x03;
    proc->context.user_ss = 0x20 | 0x03;    /* User stack segment with RPL=3 */
    proc->context.eflags = 0x202;      /* Interrupts enabled (IF=1) */
    
    /* Add to scheduler */
    scheduler_add(proc);
    
    console_print("Process: created PID ", VGA_WHITE);
    console_print_dec(proc->pid, VGA_YELLOW);
    console_print(" '", VGA_WHITE);
    console_print(proc->name, VGA_GREEN);
    console_print("' entry=0x", VGA_WHITE);
    console_print_hex((u32)entry_point, VGA_YELLOW);
    console_print(" [user]\n", VGA_WHITE);
    
    return proc;
}

/* Enter user mode for the first time
 * This should be called after creating a user process and setting it as current
 */
void process_enter_user_mode(void) {
    if (!current_process) {
        console_print("ERROR: process_enter_user_mode called with no current process\n", 0x0C);
        return;
    }
    
    if (!(current_process->flags & PROC_FLAG_USER)) {
        console_print("ERROR: process_enter_user_mode called on kernel process\n", 0x0C);
        return;
    }
    
    console_print("Entering user mode: PID ", VGA_WHITE);
    console_print_dec(current_process->pid, VGA_YELLOW);
    console_print(" stack=0x", VGA_WHITE);
    console_print_hex(current_process->user_stack_top, VGA_YELLOW);
    console_print(" entry=0x", VGA_WHITE);
    console_print_hex(current_process->context.eip, VGA_YELLOW);
    console_print("\n", VGA_WHITE);
    
    /* Set up TSS with kernel stack for this process */
    tss_set_stack(current_process->stack_top, 0x10);
    
    /* Update TSS segment in GDT before entering user mode */
    /* Note: This should be done in gdt.asm or a separate function */
    
    /* Enter user mode via assembly function */
    enter_user_mode(current_process->context.eip, current_process->user_stack_top);
    
    /* Should never return */
    while (1) {
        __asm__ volatile("hlt");
    }
}

/* Destroy a process */
void process_destroy(process_t *proc) {
    if (!proc || proc->pid == 0) {
        return;
    }
    
    /* Free kernel stack */
    if (proc->stack) {
        pmm_free((u32)proc->stack);
        proc->stack = NULL;
    }
    
    /* Free user stack */
    if (proc->user_stack) {
        pmm_free((u32)proc->user_stack);
        proc->user_stack = NULL;
    }
    
    /* Mark as zombie */
    proc->state = PROC_STATE_ZOMBIE;
    proc->pid = 0;
    proc->flags = 0;
}

/* Get a process by PID */
process_t *process_get(u32 pid) {
    int i;
    
    if (pid == 0) {
        return NULL;
    }
    
    for (i = 0; i < MAX_PROCESSES; i++) {
        if (process_table[i].pid == pid) {
            return &process_table[i];
        }
    }
    
    return NULL;
}

/* Create a user-mode process from an ELF file on disk */
process_t *process_load(const char *path) {
    process_t *proc;
    u32 kernel_stack_phys;
    
    if (!path) {
        console_print("Process: ERROR - null path\n", 0x0C);
        return NULL;
    }
    
    /* Check if file exists */
    if (!vfs_exists(path)) {
        console_print("Process: ERROR - file not found: ", 0x0C);
        console_print(path, 0x0C);
        console_print("\n", 0x0C);
        return NULL;
    }
    
    /* Open the ELF file */
    int fd = vfs_open(path, VFS_O_RDONLY);
    if (fd < 0) {
        console_print("Process: ERROR - cannot open: ", 0x0C);
        console_print(path, 0x0C);
        console_print("\n", 0x0C);
        return NULL;
    }
    
    /* Load ELF file */
    elf_load_result_t elf_result = elf_load(fd);
    vfs_close(fd);
    
    if (!elf_result.success) {
        console_print("Process: ERROR - ELF load failed: ", 0x0C);
        console_print(path, 0x0C);
        console_print("\n", 0x0C);
        return NULL;
    }
    
    /* Find free process slot */
    proc = process_find_free();
    if (!proc) {
        console_print("Process: ERROR - no free slots\n", 0x0C);
        return NULL;
    }
    
    /* Allocate kernel stack */
    kernel_stack_phys = pmm_alloc();
    if (!kernel_stack_phys) {
        console_print("Process: ERROR - kernel stack allocation failed\n", 0x0C);
        return NULL;
    }
    
    /* Initialize process structure */
    proc->pid = next_pid++;
    proc->state = PROC_STATE_READY;
    proc->flags = PROC_FLAG_USER;
    
    /* Kernel stack for syscalls/interrupts */
    proc->stack = (u8 *)kernel_stack_phys;
    proc->stack_top = kernel_stack_phys + PROC_STACK_SIZE;
    
    /* User stack - use top of allocated ELF memory for now */
    /* In a real implementation, we'd allocate a separate user stack */
    proc->user_stack = NULL;  /* Mark as using ELF memory */
    proc->user_stack_top = elf_result.load_addr + elf_result.size + PROC_USER_STACK_SIZE;
    
    proc->name = path;  /* Store path as name */
    proc->ticks = 0;
    proc->next = NULL;
    proc->prev = NULL;
    
    /* Set up initial context for user mode */
    proc->context.eip = elf_result.entry_point;
    proc->context.esp = proc->user_stack_top;
    proc->context.cs = 0x18 | 0x03;    /* User code segment with RPL=3 */
    proc->context.ds = 0x20 | 0x03;    /* User data segment with RPL=3 */
    proc->context.es = 0x20 | 0x03;
    proc->context.fs = 0x20 | 0x03;
    proc->context.gs = 0x20 | 0x03;
    proc->context.user_ss = 0x20 | 0x03;
    proc->context.eflags = 0x202;      /* Interrupts enabled */
    
    /* Add to scheduler */
    scheduler_add(proc);
    
    console_print("Process: loaded PID ", VGA_WHITE);
    console_print_dec(proc->pid, VGA_YELLOW);
    console_print(" '", VGA_WHITE);
    console_print(proc->name, VGA_GREEN);
    console_print("' entry=0x", VGA_WHITE);
    console_print_hex(proc->context.eip, VGA_YELLOW);
    console_print(" [elf]\n", VGA_WHITE);
    
    return proc;
}
