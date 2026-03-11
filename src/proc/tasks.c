/*
 * tasks.c - Demo tasks for cooperative multitasking
 *
 * Simple tasks that print messages and voluntarily yield
 * to demonstrate the round-robin scheduler.
 */

#include "types.h"
#include "process.h"
#include "scheduler.h"
#include "console.h"

#define VGA_WHITE   0xF
#define VGA_GREEN   0xA
#define VGA_YELLOW  0xE
#define VGA_CYAN    0xB
#define VGA_LTRED   0xC

/* Simple delay loop */
static void delay(void) {
    volatile u32 i;
    for (i = 0; i < 5000000; i++) {
        __asm__ volatile("nop");
    }
}

/* Task A: Prints 'A' characters */
void task_a_main(void) {
    u32 count = 0;
    
    console_print("\n[Task A] Starting...\n", VGA_GREEN);
    
    while (1) {
        console_print("A", VGA_GREEN);
        count++;
        
        /* Print count every 50 iterations */
        if (count % 50 == 0) {
            console_print("(", VGA_WHITE);
            console_print_dec(count, VGA_YELLOW);
            console_print(")", VGA_WHITE);
            console_print("\n", VGA_WHITE);
        }
        
        delay();
        
        /* Yield to next task */
        scheduler_yield();
    }
}

/* Task B: Prints 'B' characters */
void task_b_main(void) {
    u32 count = 0;
    
    console_print("\n[Task B] Starting...\n", VGA_CYAN);
    
    while (1) {
        console_print("B", VGA_CYAN);
        count++;
        
        /* Print count every 50 iterations */
        if (count % 50 == 0) {
            console_print("(", VGA_WHITE);
            console_print_dec(count, VGA_YELLOW);
            console_print(")", VGA_WHITE);
            console_print("\n", VGA_WHITE);
        }
        
        delay();
        
        /* Yield to next task */
        scheduler_yield();
    }
}

/* Initialize demo tasks */
void tasks_init(void) {
    process_t *task_a, *task_b;
    
    console_print("\n=== Creating Demo Tasks ===\n", VGA_WHITE);
    
    /* Create Task A */
    task_a = process_create("task_a", task_a_main);
    if (!task_a) {
        console_print("ERROR: Failed to create Task A\n", 0x0C);
        return;
    }
    
    /* Create Task B */
    task_b = process_create("task_b", task_b_main);
    if (!task_b) {
        console_print("ERROR: Failed to create Task B\n", 0x0C);
        return;
    }
    
    console_print("=== Demo Tasks Created ===\n\n", VGA_WHITE);
}
