/*
 * process.h - Process structure and management
 *
 * A process represents an execution context with its own:
 *   - Register state (saved when context switching)
 *   - Stack (for local variables and function calls)
 *   - State (running, ready, blocked)
 *
 * For our simple round-robin scheduler, processes are organized in
 * a circular linked list. The scheduler switches between them on
 * every timer tick.
 */

#ifndef PROCESS_H
#define PROCESS_H

#include "types.h"

/* Process states */
#define PROC_STATE_READY    0   /* Waiting to run */
#define PROC_STATE_RUNNING  1   /* Currently executing */
#define PROC_STATE_BLOCKED  2   /* Waiting for something (I/O, etc.) */
#define PROC_STATE_ZOMBIE   3   /* Terminated but not cleaned up */

/* Size of each process's kernel stack (4KB) */
#define PROC_STACK_SIZE     4096

/* Maximum number of processes */
#define MAX_PROCESSES       16

/*
 * Saved register context for x86.
 * This must match the order used in context.asm!
 * These are the registers saved by pusha plus the segment registers
 * and instruction pointer pushed by the CPU on interrupt.
 */
typedef struct {
    /* General purpose registers (pushed by pusha in this order) */
    u32 edi;
    u32 esi;
    u32 ebp;
    u32 esp;        /* This is the kernel ESP after pusha */
    u32 ebx;
    u32 edx;
    u32 ecx;
    u32 eax;
    
    /* Segment registers */
    u32 ds;
    u32 es;
    u32 fs;
    u32 gs;
    
    /* CPU pushes these on interrupt entry */
    u32 eip;
    u32 cs;
    u32 eflags;
    
    /* These are only valid if coming from user mode (not used yet) */
    u32 user_esp;
    u32 user_ss;
} context_t;

/*
 * Process Control Block (PCB)
 * Contains all information about a process
 */
typedef struct process {
    u32 pid;                    /* Process ID */
    u32 state;                  /* PROC_STATE_* */
    context_t context;          /* Saved register state */
    
    u8 *stack;                  /* Bottom of kernel stack (4KB page) */
    u32 stack_top;              /* Top of stack (initial ESP) */
    
    struct process *next;       /* Next process in circular queue */
    struct process *prev;       /* Previous process (for easy removal) */
    
    const char *name;           /* Human-readable name for debugging */
    u32 ticks;                  /* Number of timer ticks this process ran */
} process_t;

/* Current running process */
extern process_t *current_process;

/* Idle process (runs when nothing else is ready) */
extern process_t *idle_process;

/* Process table (array of all processes) */
extern process_t process_table[MAX_PROCESSES];

/* Next available PID */
extern u32 next_pid;

/* Initialize process subsystem */
void process_init(void);

/* Create a new process */
process_t *process_create(const char *name, void (*entry_point)(void));

/* Destroy a process */
void process_destroy(process_t *proc);

/* Get a process by PID */
process_t *process_get(u32 pid);

/* Idle process function (runs when no other process is ready) */
void process_idle(void);

#endif
