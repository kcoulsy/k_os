/*
 * pmm.h - Physical Memory Manager
 *
 * Manages physical RAM in 4KB pages using a bitmap allocator.
 *
 * How it works:
 *   - Each bit in the bitmap represents one 4KB page frame.
 *   - Bit = 0 means the page is free. Bit = 1 means it's in use.
 *   - To allocate: scan the bitmap for a 0 bit, set it to 1, return
 *     the physical address (bit_index * 4096).
 *   - To free: clear the bit back to 0.
 *
 * On boot we mark everything as used, then punch holes for the
 * usable RAM regions. This way any reserved memory (BIOS, MMIO,
 * kernel image, etc.) stays marked used by default.
 *
 * For now we hardcode 1MB of physical memory (256 pages).
 * This covers our real-mode-era memory map. When we add multiboot
 * or E820 detection later, we can expand.
 */

#ifndef PMM_H
#define PMM_H

#include "types.h"

#define PAGE_SIZE       4096

/* Total physical memory we manage (1MB for now) */
#define PMM_TOTAL_MEM   0x100000
#define PMM_TOTAL_PAGES (PMM_TOTAL_MEM / PAGE_SIZE)  /* 256 pages */

/* Initialize the PMM: mark all pages used, then free usable regions */
void pmm_init(void);

/* Allocate a single 4KB page. Returns physical address, or 0 on failure.
 * Address 0 is never allocated (it's in the reserved IVT area). */
u32 pmm_alloc(void);

/* Free a previously allocated page */
void pmm_free(u32 phys_addr);

/* Mark a page as used (e.g. for kernel, stack, BIOS areas) */
void pmm_mark_used(u32 phys_addr);

/* Check if a page is free (1) or used (0) */
u32 pmm_is_free(u32 phys_addr);

/* Get counts */
u32 pmm_free_pages(void);
u32 pmm_used_pages(void);

#endif
