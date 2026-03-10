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

/* External print function from kernel.c */
extern void print(const char *str, char color);
extern void print_dec(u32 value, char color);
extern void print_hex(u32 value, char color);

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
        process_table[i].stack = NULL;
        process_table[i].next = NULL;
        process_table[i].prev = NULL;
        process_table[i].name = NULL;
        process_table[i].ticks = 0;
    }
    
    next_pid = 1;
    current_process = NULL;
    idle_process = NULL;
    
    print("Process: subsystem initialized (max=", VGA_WHITE);
    print_dec(MAX_PROCESSES, VGA_YELLOW);
    print(")\n", VGA_WHITE);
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
        print("Process: ERROR - null entry point\n", 0x0C);
        return NULL;
    }
    
    /* Find free process slot */
    proc = process_find_free();
    if (!proc) {
        print("Process: ERROR - no free slots\n", 0x0C);
        return NULL;
    }
    
    /* Allocate kernel stack */
    stack_phys = pmm_alloc();
    if (!stack_phys) {
        print("Process: ERROR - stack allocation failed\n", 0x0C);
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
    
    print("Process: created PID ", VGA_WHITE);
    print_dec(proc->pid, VGA_YELLOW);
    print(" '", VGA_WHITE);
    print(proc->name, VGA_GREEN);
    print("' entry=0x", VGA_WHITE);
    print_hex((u32)entry_point, VGA_YELLOW);
    print("\n", VGA_WHITE);
    
    return proc;
}

/* Destroy a process */
void process_destroy(process_t *proc) {
    if (!proc || proc->pid == 0) {
        return;
    }
    
    /* Free stack */
    if (proc->stack) {
        pmm_free((u32)proc->stack);
        proc->stack = NULL;
    }
    
    /* Mark as zombie */
    proc->state = PROC_STATE_ZOMBIE;
    proc->pid = 0;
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
