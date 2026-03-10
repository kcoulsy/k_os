/*
 * memory.h - Memory layout and heap allocator for k_os
 *
 * Memory map (i386, no paging yet):
 *
 *   0x00000 - 0x00FFF  Reserved (real-mode IVT, BIOS data area)
 *   0x01000 - kernel   Kernel image (.text, .rodata, .data, .bss)
 *   _kernel_end - ...  Heap (grows upward)
 *   0x80000 - 0x8FFFF  Stack (grows downward from 0x90000)
 *   0xB8000 - 0xB8F9F  VGA text-mode buffer
 *
 * The heap is a simple bump allocator. It starts right after the
 * kernel's BSS section and grows toward the stack. There's no free()
 * — once you allocate, that memory is used forever. This is fine for
 * an early kernel; we'll add a real allocator later.
 */

#ifndef MEMORY_H
#define MEMORY_H

#include "types.h"

/* Symbols defined by the linker script (linker.ld).
 * We never read the "value" of these — we take their ADDRESS.
 * &_kernel_start = first byte of kernel, &_kernel_end = first byte after kernel. */
extern u32 _kernel_start;
extern u32 _kernel_end;
extern u32 _bss_start;
extern u32 _bss_end;

/* Stack sits below this address (grows downward) */
#define STACK_TOP    0x90000
#define STACK_BOTTOM 0x80000

/* Heap can grow from _kernel_end up to the stack bottom */
#define HEAP_MAX     STACK_BOTTOM

/* Initialize the heap. Call once at boot. */
void heap_init(void);

/* Allocate `size` bytes from the heap. Returns NULL if out of memory.
 * Memory is 4-byte aligned. There is no free(). */
void *kmalloc(u32 size);

/* Get heap usage info */
u32 heap_used(void);
u32 heap_free(void);

#endif
