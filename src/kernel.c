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

/* Color constants */
#define VGA_BLACK   0x0
#define VGA_GREEN   0xA
#define VGA_WHITE   0xF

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

void main(void) {
    clear_screen();
    print("Welcome to K_OS!\n", VGA_GREEN);
    print("Running in 32-bit protected mode.", VGA_WHITE);
}
