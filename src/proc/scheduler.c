/*
 * scheduler.c - Cooperative round-robin scheduler with stack switching
 *
 * Each process has its own stack. When a process yields, we switch
 * to the next process's stack and resume execution there.
 */

#include "scheduler.h"
#include "process.h"

/* External print function from kernel.c */
extern void print(const char *str, char color);
extern void print_dec(u32 value, char color);
extern void print_hex(u32 value, char color);

#define VGA_WHITE   0xF
#define VGA_GREEN   0xA
#define VGA_YELLOW  0xE
#define VGA_CYAN    0xB

/* Assembly function to switch stacks */
extern void switch_stack(u32 new_esp, void (*target)(void));

/* Number of context switches performed */
static volatile u32 context_switches = 0;

/* Number of processes in ready queue */
static volatile u32 ready_count = 0;

/* Head of the ready queue (circular linked list) */
static process_t *ready_queue = NULL;

/* Current running process */
static process_t *current = NULL;

/* Stack pointer for scheduler to return to main */
static u32 scheduler_esp = 0;

/* Initialize the scheduler */
void scheduler_init(void) {
    context_switches = 0;
    ready_count = 0;
    ready_queue = NULL;
    current = NULL;
    scheduler_esp = 0;
    
    print("Scheduler: initialized (cooperative with stack switch)\n", VGA_WHITE);
}

/* Add a process to the ready queue */
void scheduler_add(process_t *proc) {
    if (!proc) {
        return;
    }
    
    proc->state = PROC_STATE_READY;
    
    if (!ready_queue) {
        /* First process in queue - points to itself */
        ready_queue = proc;
        proc->next = proc;
        proc->prev = proc;
    } else {
        /* Insert at end of circular list (before ready_queue) */
        proc->next = ready_queue;
        proc->prev = ready_queue->prev;
        ready_queue->prev->next = proc;
        ready_queue->prev = proc;
    }
    
    ready_count++;
    
    print("Scheduler: added '", VGA_WHITE);
    print(proc->name, VGA_GREEN);
    print("' (queue: ", VGA_WHITE);
    print_dec(ready_count, VGA_YELLOW);
    print(")\n", VGA_WHITE);
}

/* Get the currently running process */
process_t *scheduler_current(void) {
    return current;
}

/* Get the next process to run (round-robin) */
process_t *scheduler_next(void) {
    if (!ready_queue || ready_count == 0) {
        return NULL;
    }
    
    if (ready_count == 1) {
        return ready_queue;
    }
    
    /* Move to next process in round-robin fashion */
    ready_queue = ready_queue->next;
    return ready_queue;
}

/* Called by timer interrupt - just tracks time */
void scheduler_tick(void) {
    if (current) {
        current->ticks++;
    }
}

/* Set up initial stack for a task and jump to it */
static void start_task(process_t *proc) {
    u32 *stack;
    
    /* Set up the process's stack with return address */
    stack = (u32 *)proc->stack_top;
    
    /* Push entry point as return address */
    stack--;
    *stack = proc->context.eip;
    
    /* Switch to process stack and "return" to entry point */
    __asm__ volatile(
        "mov %0, %%esp\n"
        "ret\n"
        :
        : "r"(stack)
        : "memory"
    );
    
    /* Never returns */
}

/* Voluntarily yield CPU to next process */
void scheduler_yield(void) {
    process_t *prev, *next;
    
    if (ready_count <= 1) {
        return;
    }
    
    prev = current;
    next = scheduler_next();
    
    if (!next || next == prev) {
        return;
    }
    
    /* Update states */
    if (prev) {
        prev->state = PROC_STATE_READY;
        /* Save current stack pointer */
        __asm__ volatile("mov %%esp, %0" : "=r"(prev->context.esp));
    }
    
    next->state = PROC_STATE_RUNNING;
    current = next;
    context_switches++;
    
    /* Debug */
    print("[Switch] ", VGA_CYAN);
    if (prev) {
        print(prev->name, VGA_WHITE);
        print(" ESP=0x", VGA_WHITE);
        print_hex(prev->context.esp, VGA_YELLOW);
        print(" -> ", VGA_WHITE);
    }
    print(next->name, VGA_GREEN);
    print(" ESP=0x", VGA_WHITE);
    print_hex(next->context.esp, VGA_YELLOW);
    print("\n", VGA_WHITE);
    
    /* Switch to next process's stack */
    if (next->context.esp == 0) {
        /* First time running this process - start fresh */
        start_task(next);
    } else {
        /* Resume from saved stack position */
        __asm__ volatile(
            "mov %0, %%esp\n"
            "ret\n"
            :
            : "r"(next->context.esp)
            : "memory"
        );
    }
    
    /* We return here when another process yields back to us */
}

/* Get number of context switches */
u32 scheduler_get_switches(void) {
    return context_switches;
}
