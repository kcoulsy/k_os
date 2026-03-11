/*
 * main.c - K_OS kernel entry point
 *
 * Initializes all subsystems, sets up the graphical desktop,
 * and drops into the shell running inside a terminal window.
 */

#include "types.h"
#include "pmm.h"
#include "paging.h"
#include "memory.h"
#include "idt.h"
#include "pic.h"
#include "timer.h"
#include "keyboard.h"
#include "tss.h"
#include "syscall.h"
#include "vfs.h"
#include "display.h"
#include "vga_text.h"
#include "shell.h"
#include "framebuffer.h"
#include "desktop.h"
#include "terminal.h"

/* Display vtable — global, used by display.h macros */
display_vtable_t display;

void main(void) {
    /* Initialize subsystems in dependency order */
    pmm_init();
    paging_init();
    heap_init();
    idt_init();
    pic_init();
    timer_init();
    keyboard_init();
    tss_init();
    syscall_init();

    /* Initialize filesystem (non-fatal if no disk) */
    int fs_ok = (vfs_init() == 0);

    /* Enable interrupts */
    __asm__ volatile("sti");

    /* Initialize graphical desktop */
    desktop_init();

    /* Create terminal window */
    terminal_init();

    /* Wire display vtable to terminal */
    display.putchar   = terminal_putchar;
    display.print     = terminal_print;
    display.print_hex = terminal_print_hex;
    display.print_dec = terminal_print_dec;
    display.clear     = terminal_clear;
    display.readline  = terminal_readline;

    /* Now all console_print / console_readline calls go through the terminal */

    /* ASCII splash screen */
    u8 logo_col = 0x0B;    /* LTCYAN on BLACK */
    u8 welcome_col = 0x0A; /* LTGREEN on BLACK */
    u8 info_col = 0x07;    /* LTGRAY on BLACK */
    u8 val_col = 0x0E;     /* YELLOW on BLACK */

    console_print("\n", info_col);
    console_print("     _  __           ___  ____\n", logo_col);
    console_print("    | |/ /          / _ \\/ ___|\n", logo_col);
    console_print("    | ' /   _____  | | | \\___ \\\n", logo_col);
    console_print("    | . \\  |_____| | |_| |___) |\n", logo_col);
    console_print("    |_|\\_\\          \\___/|____/\n", logo_col);
    console_print("\n", info_col);
    console_print("         Welcome to K_OS v0.1\n", welcome_col);
    console_print("\n", info_col);

    /* Boot status */
    console_print("  Memory:     ", info_col);
    console_print_dec(pmm_free_pages() * 4, val_col);
    console_print(" KB free\n", info_col);

    console_print("  Filesystem: ", info_col);
    if (fs_ok)
        console_print("FAT32 mounted\n", welcome_col);
    else
        console_print("no disk\n", 0x0C);

    console_print("\n  Type 'help' for available commands.\n\n", info_col);

    /* Enter shell (runs inside terminal window) */
    shell_init();
    shell_run();

    /* Should never reach here */
    while (1)
        __asm__ volatile("hlt");
}
