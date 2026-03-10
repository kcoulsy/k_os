/*
 * kernel.c - The k_os kernel (Phase 8: User Mode)
 *
 * This is where C code begins. No standard library — no printf,
 * no malloc, no nothing. We're on bare metal.
 *
 * Phase 8 adds user mode (Ring 3) support with system calls.
 * User programs run isolated from the kernel and use int 0x80
 * to request kernel services.
 */

#include "types.h"
#include "memory.h"
#include "pmm.h"
#include "paging.h"
#include "idt.h"
#include "pic.h"
#include "timer.h"
#include "keyboard.h"
#include "tss.h"
#include "syscall.h"
#include "process.h"
#include "scheduler.h"
#include "user_tasks.h"
#include "vfs.h"

/* Color constants */
#define VGA_BLACK   0x0
#define VGA_GREEN   0xA
#define VGA_WHITE   0xF
#define VGA_CYAN    0xB
#define VGA_LTRED   0xC
#define VGA_YELLOW  0xE

/* VGA text buffer starts here */
volatile char *video = (volatile char *)0xB8000;

void clear_screen(void) {
    for (int i = 0; i < 80 * 25 * 2; i += 2) {
        video[i] = ' ';
        video[i + 1] = VGA_BLACK;
    }
}

void print(const char *str, char color) {
    static int offset = 0;
    for (int i = 0; str[i] != '\0'; i++) {
        if (str[i] == '\n') {
            offset = (offset / 160 + 1) * 160;
            continue;
        }
        video[offset] = str[i];
        video[offset + 1] = color;
        offset += 2;
    }
}

void print_hex(u32 value, char color) {
    char buf[11];
    const char *hex = "0123456789ABCDEF";
    buf[0] = '0';
    buf[1] = 'x';
    for (int i = 7; i >= 0; i--) {
        buf[2 + (7 - i)] = hex[(value >> (i * 4)) & 0xF];
    }
    buf[10] = '\0';
    print(buf, color);
}

void print_dec(u32 value, char color) {
    if (value == 0) {
        print("0", color);
        return;
    }
    char buf[11];
    int i = 10;
    buf[i] = '\0';
    while (value > 0) {
        buf[--i] = '0' + (value % 10);
        value /= 10;
    }
    print(&buf[i], color);
}

void main(void) {
    /* Early debug: Write directly to VGA */
    volatile char *vga = (volatile char *)0xC00B8000;
    vga[0] = 'K';
    vga[1] = 0x0A;
    vga[2] = '8';
    vga[3] = 0x0A;
    
    clear_screen();
    print("========================================\n", VGA_GREEN);
    print("     K_OS - Phase 8: User Mode\n", VGA_GREEN);
    print("========================================\n\n", VGA_GREEN);

    /* Initialize subsystems in dependency order */
    print("Initializing subsystems...\n\n", VGA_WHITE);

    print("1", VGA_YELLOW);
    pmm_init();
    print("2", VGA_YELLOW);
    paging_init();
    print("3", VGA_YELLOW);
    heap_init();
    print("4", VGA_YELLOW);
    idt_init();
    print("5", VGA_YELLOW);
    pic_init();
    print("6", VGA_YELLOW);
    timer_init();
    print("7", VGA_YELLOW);
    keyboard_init();
    print("8", VGA_YELLOW);

    /* Initialize Phase 8 components */
    print("Before tss_init\n", VGA_GREEN);
    tss_init();
    print("After tss_init\n", VGA_GREEN);
    syscall_init();
    print("After syscall_init\n", VGA_GREEN);

    /* Initialize filesystem */
    print("Before vfs_init\n", VGA_GREEN);
    if (vfs_init() == 0) {
        print("Filesystem: ", VGA_WHITE);
        print("FAT32 root mounted\n", VGA_GREEN);
    } else {
        print("Filesystem: ", VGA_WHITE);
        print("No disk detected\n", VGA_LTRED);
    }
    print("After vfs_init\n", VGA_GREEN);

    /* Enable interrupts */
    __asm__ volatile("sti");

    /* Boot status */
    print("Memory:    ", VGA_WHITE);
    print_dec(pmm_free_pages() * 4, VGA_YELLOW);
    print(" KB free\n", VGA_WHITE);

    print("IDT:       ", VGA_WHITE);
    print("exceptions + IRQs + syscalls\n", VGA_GREEN);

    print("PIC:       ", VGA_WHITE);
    print("remapped (IRQ 0-15 -> vectors 32-47)\n", VGA_GREEN);

    print("Timer:     ", VGA_WHITE);
    print("100 Hz PIT\n", VGA_GREEN);

    print("TSS:       ", VGA_WHITE);
    print("initialized for Ring 3 transitions\n", VGA_GREEN);

    print("Syscalls:  ", VGA_WHITE);
    print("int 0x80 interface\n", VGA_GREEN);

    print("Filesystem:", VGA_WHITE);
    print("FAT32 with VFS layer\n\n", VGA_GREEN);

    /* Initialize multitasking */
    print("--- Initializing Multitasking ---\n", VGA_WHITE);
    scheduler_init();
    process_init();

    /* Create user-mode processes */
    print("\n=== Creating User-Mode Processes ===\n", VGA_WHITE);
    print("(These will run in Ring 3!)\n\n", VGA_CYAN);

    /* Initialize user tasks - this creates the user processes */
    user_tasks_init();

    print("\n=== Filesystem Test ===\n", VGA_WHITE);
    if (vfs_exists("/")) {
        print("Root directory exists\n", VGA_GREEN);
    }
    
    /* Try to load a program from disk if it exists */
    if (vfs_exists("/BIN/TEST.ELF")) {
        print("Found /BIN/TEST.ELF - loading from disk...\n", VGA_GREEN);
        process_t *disk_proc = process_load("/BIN/TEST.ELF");
        if (disk_proc) {
            print("Successfully loaded process from disk!\n", VGA_GREEN);
        }
    } else {
        print("No /BIN/TEST.ELF found on disk\n", VGA_YELLOW);
    }

    print("\n=== Starting User Mode ===\n", VGA_WHITE);
    print("Entering Ring 3 for the first time...\n\n", VGA_CYAN);

    /* Get the first process from the scheduler */
    process_t *first = scheduler_next();
    if (first) {
        first->state = PROC_STATE_RUNNING;
        current_process = first;

        print("Starting first user process: ", VGA_WHITE);
        print(first->name, VGA_GREEN);
        print(" (PID ", VGA_WHITE);
        print_dec(first->pid, VGA_YELLOW);
        print(")\n", VGA_WHITE);

        /* Enter user mode! This transitions from Ring 0 to Ring 3 */
        process_enter_user_mode();

        /* Should never reach here - process_enter_user_mode doesn't return */
        print("ERROR: Returned from user mode unexpectedly!\n", VGA_LTRED);
    } else {
        print("ERROR: No user processes available!\n", VGA_LTRED);
    }

    /* Emergency fallback - if we somehow get here */
    print("\nKernel entering emergency loop.\n", VGA_LTRED);
    while (1) {
        __asm__ volatile("hlt");
    }
}
