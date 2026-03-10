/* linker.ld - Tells the linker how to lay out the kernel binary.
 *
 * Higher Half Kernel: Kernel is linked at 0xC0000000 but loaded at 0x1000.
 * The bootstrap assembly sets up page tables to map 0xC0000000 -> 0x00000000.
 *
 * Virtual memory map:
 *   0xC0000000 - 0xC000FFFF : First 64KB (not used by kernel)
 *   0xC0010000              : Kernel start (actual entry point)
 *   0xC0010000 - .text      : Code
 *              ... .rodata   : Read-only data
 *              ... .data     : Initialized data
 *              ... .bss      : Uninitialized data (zeroed)
 *   _kernel_end             : First free byte after kernel
 *   0xC0100000 - 0xC8000000 : Kernel heap
 *   0xC00B8000              : VGA text buffer (virtual address)
 *
 * Physical memory map (at boot):
 *   0x10000                 : Kernel loaded here by bootloader
 *   0x10000 - _kernel_end   : Kernel image
 */
ENTRY(main)

SECTIONS {
    /* Higher half kernel base address */
    . = 0xC0010000;

    _kernel_start = .;

    .text : {
        *(.text)
    }

    .rodata : {
        *(.rodata*)
    }

    .data : {
        *(.data)
    }

    .bss : {
        _bss_start = .;
        *(.bss)
        *(COMMON)
        _bss_end = .;
    }

    /* Align to 4-byte boundary so heap starts cleanly */
    . = ALIGN(4);
    _kernel_end = .;
}
