/* linker.ld - Tells the linker how to lay out the kernel binary.
 *
 * Key point: the kernel gets loaded to address 0x1000 by the bootloader,
 * so all addresses must be relative to that.
 */
ENTRY(main)

SECTIONS {
    /* Start at the address where the bootloader loads us */
    . = 0x1000;

    /* Code comes first — kernel_entry.asm must be at the very start
       so it's the first thing that executes */
    .text : { *(.text) }

    /* Read-only data (string literals, etc) */
    .rodata : { *(.rodata) }

    /* Initialized global variables */
    .data : { *(.data) }

    /* Uninitialized globals (zeroed out) */
    .bss : { *(.bss) }
}
