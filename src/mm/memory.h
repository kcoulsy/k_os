/*
 * memory.h - Kernel heap allocator (backed by the PMM)
 *
 * kmalloc/kfree provide arbitrary-sized allocations on top of the
 * physical page allocator. The heap is built from 4KB pages requested
 * from the PMM via pmm_alloc().
 *
 * How it works:
 *   - The heap is a linked list of free blocks.
 *   - Each block (free or allocated) has a small header storing its
 *     size and whether it's free.
 *   - kmalloc: walks the free list looking for a block that fits.
 *     If none, asks the PMM for a new page and carves it up.
 *   - kfree: marks the block as free and merges it with adjacent
 *     free blocks to reduce fragmentation.
 *
 * Memory map (i386, no paging yet):
 *   0x00000 - 0x00FFF  Reserved (real-mode IVT, BIOS data area)
 *   0x01000 - kernel   Kernel image (.text, .rodata, .data, .bss)
 *   PMM-managed pages   Heap pages (allocated on demand from PMM)
 *   0x80000 - 0x8FFFF  Stack (grows downward from 0x90000)
 *   0xB8000 - 0xB8F9F  VGA text-mode buffer
 */

#ifndef MEMORY_H
#define MEMORY_H

#include "types.h"

/* Symbols defined by the linker script (linker.ld). */
extern u32 _kernel_start;
extern u32 _kernel_end;
extern u32 _bss_start;
extern u32 _bss_end;

/* Stack sits below this address (grows downward) */
#define STACK_TOP    0x90000
#define STACK_BOTTOM 0x80000

/* Block header — sits right before every allocation.
 * Both free and allocated blocks have one of these. */
typedef struct block_header {
    u32 size;                    /* usable bytes (not counting header) */
    u32 free;                    /* 1 = free, 0 = in use */
    struct block_header *next;   /* next block in the list */
} block_header_t;

#define HEADER_SIZE sizeof(block_header_t)

/* Initialize the heap. Call once at boot, AFTER pmm_init(). */
void heap_init(void);

/* Allocate `size` bytes. Returns NULL if out of memory.
 * Memory is 4-byte aligned. */
void *kmalloc(u32 size);

/* Free a previously kmalloc'd pointer. */
void kfree(void *ptr);

/* Get heap stats */
u32 heap_used(void);
u32 heap_free(void);

#endif
