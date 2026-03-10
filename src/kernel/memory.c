/*
 * memory.c - Bump allocator for k_os
 *
 * This is the simplest possible heap: a pointer that starts at the
 * end of the kernel and moves forward with each allocation.
 * No free(), no fragmentation tracking. Just bump and go.
 *
 * Good enough for early kernel bringup. We'll replace this with
 * a proper allocator (free list or bitmap) when we need free().
 */

#include "memory.h"

/* Current top of the heap — next allocation starts here */
static u32 heap_current;

void heap_init(void) {
    /* Start allocating right after the kernel image.
     * &_kernel_end is the linker-provided symbol = first free byte. */
    heap_current = (u32)&_kernel_end;
}

void *kmalloc(u32 size) {
    if (size == 0)
        return NULL;

    /* Align up to 4 bytes */
    u32 aligned = (heap_current + 3) & ~(u32)3;

    if (aligned + size > HEAP_MAX)
        return NULL;  /* Out of memory */

    heap_current = aligned + size;
    return (void *)aligned;
}

u32 heap_used(void) {
    return heap_current - (u32)&_kernel_end;
}

u32 heap_free(void) {
    return HEAP_MAX - heap_current;
}
