/*
 * memory.c - Kernel heap allocator (free list, backed by PMM)
 *
 * The heap is a linked list of blocks. Each block has a header
 * followed by usable memory:
 *
 *   [ header (12 bytes) ][ usable payload (N bytes) ]
 *
 * When we need more memory, we ask the PMM for a 4KB page and
 * add it to the list as one big free block. When we free memory,
 * we merge adjacent free blocks to fight fragmentation.
 *
 * This is a first-fit allocator: kmalloc walks the list and takes
 * the first block that's big enough. Simple but effective.
 */

#include "memory.h"
#include "vmm.h"
#include "paging.h"
#include "pmm.h"

/* Head of the block list */
static block_header_t *heap_head = NULL;

/* Request a new page from the VMM and add it as a free block.
 * Returns the new block, or NULL if out of memory. */
static block_header_t *expand_heap(void) {
    void *page = vmm_alloc_and_map(1, PAGE_PRESENT | PAGE_RW);
    if (page == NULL)
        return NULL;

    block_header_t *block = (block_header_t *)page;
    block->size = PAGE_SIZE - HEADER_SIZE;
    block->free = 1;
    block->next = NULL;

    /* Append to end of list */
    if (!heap_head) {
        heap_head = block;
    } else {
        block_header_t *curr = heap_head;
        while (curr->next)
            curr = curr->next;
        curr->next = block;
    }

    return block;
}

/* Split a block if it's big enough to hold the allocation
 * plus a new free block with at least 1 usable byte. */
static void split_block(block_header_t *block, u32 size) {
    u32 remaining = block->size - size - HEADER_SIZE;

    /* Only split if the leftover is big enough to be useful.
     * Minimum: header + 4 bytes of usable space. */
    if (block->size < size + HEADER_SIZE + 4)
        return;

    block_header_t *new_block = (block_header_t *)((u8 *)block + HEADER_SIZE + size);
    new_block->size = remaining;
    new_block->free = 1;
    new_block->next = block->next;

    block->size = size;
    block->next = new_block;
}

/* Merge consecutive free blocks to reduce fragmentation */
static void merge_free_blocks(void) {
    block_header_t *curr = heap_head;
    while (curr && curr->next) {
        if (curr->free && curr->next->free) {
            /* Check if blocks are physically adjacent */
            u8 *end_of_curr = (u8 *)curr + HEADER_SIZE + curr->size;
            if (end_of_curr == (u8 *)curr->next) {
                curr->size += HEADER_SIZE + curr->next->size;
                curr->next = curr->next->next;
                continue;  /* Check again — might merge 3+ blocks */
            }
        }
        curr = curr->next;
    }
}

void heap_init(void) {
    heap_head = NULL;
    /* Initialize VMM first */
    extern void vmm_init(void);
    vmm_init();
    /* First kmalloc call will trigger expand_heap automatically */
}

void *kmalloc(u32 size) {
    if (size == 0)
        return NULL;

    /* Align to 4 bytes */
    size = (size + 3) & ~(u32)3;

    /* First fit: walk the list for a free block that's big enough */
    block_header_t *curr = heap_head;
    while (curr) {
        if (curr->free && curr->size >= size) {
            split_block(curr, size);
            curr->free = 0;
            /* Return pointer just past the header */
            return (void *)((u8 *)curr + HEADER_SIZE);
        }
        curr = curr->next;
    }

    /* No block found — get a new page from the PMM */
    block_header_t *new_block = expand_heap();
    if (!new_block)
        return NULL;

    /* If requested size is larger than one page can hold, tough luck
     * for now. Multi-page allocations are a future enhancement. */
    if (new_block->size < size)
        return NULL;

    split_block(new_block, size);
    new_block->free = 0;
    return (void *)((u8 *)new_block + HEADER_SIZE);
}

void kfree(void *ptr) {
    if (!ptr)
        return;

    /* The header sits right before the pointer we gave out */
    block_header_t *block = (block_header_t *)((u8 *)ptr - HEADER_SIZE);
    block->free = 1;

    merge_free_blocks();
}

u32 heap_used(void) {
    u32 used = 0;
    block_header_t *curr = heap_head;
    while (curr) {
        if (!curr->free)
            used += curr->size;
        curr = curr->next;
    }
    return used;
}

u32 heap_free(void) {
    u32 free_bytes = 0;
    block_header_t *curr = heap_head;
    while (curr) {
        if (curr->free)
            free_bytes += curr->size;
        curr = curr->next;
    }
    return free_bytes;
}
