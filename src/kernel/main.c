/*
 * main.c - K_OS kernel entry point
 *
 * Initializes all subsystems, displays the splash screen,
 * and drops into the shell command loop.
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
#include "console.h"
#include "vga_text.h"
#include "shell.h"

void main(void) {
    /* Early debug: Write directly to VGA before paging remaps it */
    volatile char *vga = (volatile char *)0xC00B8000;
    vga[0] = 'K';
    vga[1] = 0x0A;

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

    /* Initialize display */
    console_init();

    /* Initialize filesystem (non-fatal if no disk) */
    int fs_ok = (vfs_init() == 0);

    /* Enable interrupts */
    __asm__ volatile("sti");

    /* ASCII splash screen */
    u8 logo_col = VGA_COLOR(VGA_LTCYAN, VGA_BLACK);
    u8 welcome_col = VGA_COLOR(VGA_LTGREEN, VGA_BLACK);
    u8 info_col = VGA_COLOR(VGA_LTGRAY, VGA_BLACK);
    u8 val_col = VGA_COLOR(VGA_YELLOW, VGA_BLACK);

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
        console_print("no disk\n", VGA_COLOR(VGA_LTRED, VGA_BLACK));

    console_print("\n  Type 'help' for available commands.\n\n", info_col);

    /* Enter shell */
    shell_init();
    shell_run();

    /* Should never reach here */
    while (1)
        __asm__ volatile("hlt");
}
