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

/* Color constants */
#define VGA_BLACK   0x0
#define VGA_GREEN   0xA
#define VGA_WHITE   0xF
#define VGA_CYAN    0xB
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
            /* Move to start of next row (each row = 80 chars * 2 bytes) */
            offset = (offset / 160 + 1) * 160;
            continue;
        }
        video[offset] = str[i];
        video[offset + 1] = color;
        offset += 2;
    }
}

/* Print a u32 as hex (e.g., 0x0001A000) */
void print_hex(u32 value, char color) {
    char buf[11]; /* "0x" + 8 hex digits + null */
    const char *hex = "0123456789ABCDEF";
    buf[0] = '0';
    buf[1] = 'x';
    for (int i = 7; i >= 0; i--) {
        buf[2 + (7 - i)] = hex[(value >> (i * 4)) & 0xF];
    }
    buf[10] = '\0';
    print(buf, color);
}

/* Print a u32 as decimal */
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

    /* Initialize subsystems — PMM first, then heap (heap needs PMM) */
    pmm_init();
    heap_init();

    /* Show memory layout */
    print("Memory Layout:\n", VGA_CYAN);

    print("  Kernel:  ", VGA_WHITE);
    print_hex((u32)&_kernel_start, VGA_YELLOW);
    print(" - ", VGA_WHITE);
    print_hex((u32)&_kernel_end, VGA_YELLOW);
    print("\n", VGA_WHITE);

    print("  Stack:   ", VGA_WHITE);
    print_hex(STACK_BOTTOM, VGA_YELLOW);
    print(" - ", VGA_WHITE);
    print_hex(STACK_TOP, VGA_YELLOW);
    print("\n", VGA_WHITE);

    print("  PMM free: ", VGA_WHITE);
    print_dec(pmm_free_pages(), VGA_YELLOW);
    print(" pages (", VGA_WHITE);
    print_dec(pmm_free_pages() * 4, VGA_YELLOW);
    print(" KB)\n\n", VGA_WHITE);

    /* Test kmalloc — first call triggers a PMM page allocation */
    print("Heap test (kmalloc/kfree backed by PMM):\n", VGA_CYAN);

    void *a = kmalloc(64);
    void *b = kmalloc(128);
    void *c = kmalloc(256);

    print("  kmalloc(64)  = ", VGA_WHITE);
    print_hex((u32)a, VGA_YELLOW);
    print("\n", VGA_WHITE);

    print("  kmalloc(128) = ", VGA_WHITE);
    print_hex((u32)b, VGA_YELLOW);
    print("\n", VGA_WHITE);

    print("  kmalloc(256) = ", VGA_WHITE);
    print_hex((u32)c, VGA_YELLOW);
    print("\n", VGA_WHITE);

    print("  Heap used: ", VGA_WHITE);
    print_dec(heap_used(), VGA_YELLOW);
    print("  free: ", VGA_WHITE);
    print_dec(heap_free(), VGA_YELLOW);
    print("\n", VGA_WHITE);

    /* Free the middle block and allocate again — should reuse it */
    print("  kfree(b)\n", VGA_CYAN);
    kfree(b);

    print("  Heap used: ", VGA_WHITE);
    print_dec(heap_used(), VGA_YELLOW);
    print("  free: ", VGA_WHITE);
    print_dec(heap_free(), VGA_YELLOW);
    print("\n", VGA_WHITE);

    void *d = kmalloc(100);
    print("  kmalloc(100) = ", VGA_WHITE);
    print_hex((u32)d, VGA_YELLOW);
    print("  (reused!)\n", VGA_WHITE);

    /* Free everything */
    kfree(a);
    kfree(c);
    kfree(d);

    print("  kfree(a,c,d)\n", VGA_CYAN);
    print("  Heap used: ", VGA_WHITE);
    print_dec(heap_used(), VGA_YELLOW);
    print("  free: ", VGA_WHITE);
    print_dec(heap_free(), VGA_YELLOW);
    print("\n", VGA_WHITE);

    print("  PMM free: ", VGA_WHITE);
    print_dec(pmm_free_pages(), VGA_YELLOW);
    print(" pages\n", VGA_WHITE);
}
