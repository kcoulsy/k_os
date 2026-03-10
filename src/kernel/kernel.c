/*
 * kernel.c - The k_os kernel
 *
 * This is where C code begins. No standard library — no printf,
 * no malloc, no nothing. We're on bare metal.
 *
 * VGA text mode: video memory starts at 0xB8000.
 * Each character on screen = 2 bytes:
 *   byte 0: ASCII character
 *   byte 1: color attribute (foreground + background)
 *
 * The screen is 80 columns x 25 rows = 4000 bytes.
 */

#include "types.h"
#include "memory.h"
#include "pmm.h"
#include "paging.h"
#include "idt.h"
#include "pic.h"
#include "timer.h"
#include "keyboard.h"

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
    clear_screen();
    print("Welcome to K_OS!\n", VGA_GREEN);
    print("Running in 32-bit protected mode.\n\n", VGA_WHITE);

    /* Initialize subsystems in dependency order */
    pmm_init();
    paging_init();
    heap_init();
    idt_init();
    pic_init();
    timer_init();
    keyboard_init();

    /* Enable interrupts — the CPU has been running with IF=0 since
     * we entered protected mode. Now that IDT + PIC are set up,
     * it's safe to turn them on. */
    __asm__ volatile("sti");

    /* Boot status */
    print("Memory:   ", VGA_WHITE);
    print_dec(pmm_free_pages() * 4, VGA_YELLOW);
    print(" KB free\n", VGA_WHITE);

    print("IDT:      ", VGA_WHITE);
    print("exceptions + IRQs\n", VGA_GREEN);

    print("PIC:      ", VGA_WHITE);
    print("remapped (IRQ 0-15 -> vectors 32-47)\n", VGA_GREEN);

    print("Timer:    ", VGA_WHITE);
    print("100 Hz PIT\n", VGA_GREEN);

    print("Keyboard: ", VGA_WHITE);
    print("PS/2 scancode set 1\n\n", VGA_GREEN);

    print("Type something:\n", VGA_CYAN);
    print("> ", VGA_WHITE);

    /* Main loop — echo keyboard input */
    while (1) {
        if (keyboard_has_key()) {
            char c = keyboard_getchar();
            if (c == '\n') {
                print("\n> ", VGA_WHITE);
            } else if (c == '\b') {
                /* Backspace: we'd need cursor tracking to do this
                 * properly. For now, just show it. */
                print("\b", VGA_WHITE);
            } else {
                char str[2] = {c, '\0'};
                print(str, VGA_GREEN);
            }
        }

        /* Halt until the next interrupt — saves CPU cycles.
         * The hlt instruction stops the CPU until an IRQ fires,
         * then execution continues here. */
        __asm__ volatile("hlt");
    }
}
