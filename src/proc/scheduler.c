/*
 * scheduler.c - Cooperative round-robin scheduler with stack switching
 *
 * Each process has its own stack. When a process yields, we switch
 * to the next process's stack and resume execution there.
 */

#include "scheduler.h"
#include "process.h"
#include "console.h"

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
    
    console_print("Scheduler: initialized (cooperative with stack switch)\n", VGA_WHITE);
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
    
    console_print("Scheduler: added '", VGA_WHITE);
    console_print(proc->name, VGA_GREEN);
    console_print("' (queue: ", VGA_WHITE);
    console_print_dec(ready_count, VGA_YELLOW);
    console_print(")\n", VGA_WHITE);
}

/* Get the currently running process */
process_t *scheduler_current(void) {
    return current;
}

/* Get the next process to run (round-robin, skipping BLOCKED) */
process_t *scheduler_next(void) {
    if (!ready_queue || ready_count == 0) {
        return NULL;
    }

    /* Walk the circular list to find the next READY/RUNNING process */
    process_t *start = ready_queue->next;
    process_t *p = start;
    do {
        if (p->state == PROC_STATE_READY || p->state == PROC_STATE_RUNNING) {
            ready_queue = p;
            return p;
        }
        p = p->next;
    } while (p != start);

    /* All processes are blocked - return NULL (caller should idle) */
    return NULL;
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

/* Start the scheduler - begin running the first process (does not return) */
void scheduler_start(void) {
    process_t *first = scheduler_next();
    if (!first) {
        /* No processes to run */
        while (1) __asm__ volatile("hlt");
    }

    first->state = PROC_STATE_RUNNING;
    current = first;
    start_task(first);

    /* Never returns */
}

/* Voluntarily yield CPU to next process */
void scheduler_yield(void) {
    process_t *prev, *next;

    prev = current;
    next = scheduler_next();

    if (!next) {
        /* All processes are blocked - idle until an interrupt wakes one */
        if (prev && prev->state == PROC_STATE_BLOCKED) {
            __asm__ volatile("sti; hlt");
            return;
        }
        return;
    }

    if (next == prev) {
        return;
    }

    /* Update states - only set prev to READY if it wasn't explicitly BLOCKED */
    if (prev) {
        if (prev->state == PROC_STATE_RUNNING)
            prev->state = PROC_STATE_READY;
        /* Save current stack pointer */
        __asm__ volatile("mov %%esp, %0" : "=r"(prev->context.esp));
    }

    next->state = PROC_STATE_RUNNING;
    current = next;
    context_switches++;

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

/* Unblock a process (make it ready to run again) */
void scheduler_unblock(process_t *proc) {
    if (proc && proc->state == PROC_STATE_BLOCKED) {
        proc->state = PROC_STATE_READY;
    }
}

/* Get number of context switches */
u32 scheduler_get_switches(void) {
    return context_switches;
}
