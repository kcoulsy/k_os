/* linker.ld - Tells the linker how to lay out the kernel binary.
 *
 * Key point: the kernel gets loaded to address 0x1000 by the bootloader,
 * so all addresses must be relative to that.
 *
 * Memory map:
 *   0x01000            Kernel start (loaded by bootloader)
 *   0x01000 - .text    Code
 *          ... .rodata  Read-only data
 *          ... .data    Initialized data
 *          ... .bss     Uninitialized data (zeroed)
 *   _kernel_end        First free byte after kernel
 *   _kernel_end - 0x7FFFF  Heap (grows up)
 *   0x80000 - 0x8FFFF  Stack (grows down, ESP starts at 0x90000)
 *   0xB8000            VGA text buffer
 */
ENTRY(main)

SECTIONS {
    . = 0x1000;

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
