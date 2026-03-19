/*
 * scheduler.h - Process scheduler interface
 *
 * Simple round-robin scheduler for cooperative multitasking.
 * Processes voluntarily yield control, timer just tracks time.
 */

#ifndef SCHEDULER_H
#define SCHEDULER_H

#include "types.h"
#include "process.h"

/* Time slice in timer ticks (each tick = 10ms at 100Hz) */
#define SCHEDULER_QUANTUM   5

/* Initialize the scheduler */
void scheduler_init(void);

/* Add a process to the ready queue */
void scheduler_add(process_t *proc);

/* Get the currently running process */
process_t *scheduler_current(void);

/* Get the next process to run (round-robin) */
process_t *scheduler_next(void);

/* Called by timer interrupt */
void scheduler_tick(void);

/* Start running the first process (does not return) */
void scheduler_start(void);

/* Voluntarily yield CPU to next process */
void scheduler_yield(void);

/* Unblock a process (make it ready to run again) */
void scheduler_unblock(process_t *proc);

/* Get number of context switches performed */
u32 scheduler_get_switches(void);

#endif
