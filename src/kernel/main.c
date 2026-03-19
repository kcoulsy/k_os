/*
 * main.c - K_OS kernel entry point
 *
 * Initializes all subsystems, sets up the graphical desktop,
 * and runs the compositor loop with cooperative terminal/shell.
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
#include "compositor.h"
#include "winsrv.h"
#include "desktop_shell.h"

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

    /* Initialize graphical desktop (framebuffer, mouse, events, WM) */
    desktop_init();

    /* Initialize window server (per-process event queues) */
    winsrv_init();

    /* Create terminal window */
    terminal_init();

    /* Initialize desktop shell (taskbar) */
    desktop_shell_init();

    /* Wire display vtable to terminal */
    display.putchar   = terminal_putchar;
    display.print     = terminal_print;
    display.print_hex = terminal_print_hex;
    display.print_dec = terminal_print_dec;
    display.clear     = terminal_clear;
    display.readline  = terminal_readline;

    /* ASCII splash screen */
    u8 logo_col = 0x0B;
    u8 welcome_col = 0x0A;
    u8 info_col = 0x07;
    u8 val_col = 0x0E;

    console_print("\n", info_col);
    console_print("     _  __           ___  ____\n", logo_col);
    console_print("    | |/ /          / _ \\/ ___|\n", logo_col);
    console_print("    | ' /   _____  | | | \\___ \\\n", logo_col);
    console_print("    | . \\  |_____| | |_| |___) |\n", logo_col);
    console_print("    |_|\\_\\          \\___/|____/\n", logo_col);
    console_print("\n", info_col);
    console_print("         Welcome to K_OS v0.1\n", welcome_col);
    console_print("\n", info_col);

    console_print("  Memory:     ", info_col);
    console_print_dec(pmm_free_pages() * 4, val_col);
    console_print(" KB free\n", info_col);

    console_print("  Filesystem: ", info_col);
    if (fs_ok)
        console_print("FAT32 mounted\n", welcome_col);
    else
        console_print("no disk\n", 0x0C);

    console_print("\n  Type 'help' for available commands.\n\n", info_col);

    /* Render initial frame so splash screen is visible */
    compositor_frame();

    /* Enter shell (runs inside terminal window) */
    shell_init();
    shell_run();

    /* Should never reach here */
    while (1)
        __asm__ volatile("hlt");
}
