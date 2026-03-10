/*
 * tasks.h - Demo tasks interface
 */

#ifndef TASKS_H
#define TASKS_H

/* Initialize and create demo tasks */
void tasks_init(void);

/* Individual task entry points (can also be used directly) */
void task_a_main(void);
void task_b_main(void);
void task_c_main(void);

#endif
