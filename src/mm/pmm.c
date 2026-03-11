/*
 * pmm.c - Physical Memory Manager (bitmap allocator)
 *
 * The bitmap lives as a static array inside the kernel's BSS.
 * Each u32 holds 32 bits = 32 pages = 128KB of physical memory.
 * For 4096 pages (16MB) we need 4096/32 = 128 u32s = 512 bytes.
 *
 * Bit layout within each u32:
 *   bit 0 = lowest page in that group
 *   bit 31 = highest page in that group
 *
 * Convention: 0 = free, 1 = used
 */

#include "pmm.h"
#include "memory.h"
#include "paging.h"

#define BITMAP_SIZE (PMM_TOTAL_PAGES / 32)  /* 8 u32s for 256 pages */

static u32 bitmap[BITMAP_SIZE];

/* Helper: convert physical address to page index */
static u32 addr_to_page(u32 addr) {
    return addr / PAGE_SIZE;
}

/* Helper: set bit (mark page as used) */
static void bitmap_set(u32 page) {
    bitmap[page / 32] |= (1 << (page % 32));
}

/* Helper: clear bit (mark page as free) */
static void bitmap_clear(u32 page) {
    bitmap[page / 32] &= ~(1 << (page % 32));
}

/* Helper: test bit (1 = used, 0 = free) */
static u32 bitmap_test(u32 page) {
    return (bitmap[page / 32] >> (page % 32)) & 1;
}

void pmm_init(void) {
    /* Step 1: Mark ALL pages as used.
     * This is the safe default — anything we don't explicitly free
     * stays reserved (BIOS data, MMIO, etc.) */
    for (u32 i = 0; i < BITMAP_SIZE; i++) {
        bitmap[i] = 0xFFFFFFFF;
    }

    /* Step 2: Free usable regions up to 16MB.
     *
     * Physical memory map:
     *   0x00000 - 0x00FFF  Reserved (IVT, BIOS data)   - stays used
     *   0x01000 - kernel   Kernel image                 - stays used
     *   kernel_end - 0x6FFFF  FREE for allocation
     *   0x70000 - 0x72FFF  Bootstrap page tables        - stays used
     *   0x73000 - 0x7FFFF  FREE for allocation
     *   0x80000 - 0x8FFFF  Stack                        - stays used
     *   0x90000 - 0x9FFFF  Extended BIOS data           - stays used
     *   0xA0000 - 0xFFFFF  Video memory, ROM, MMIO      - stays used
     *   0x100000 - 0xFFFFFF  FREE (extended memory up to 16MB)
     */
    u32 kernel_end_phys = VIRT_TO_PHYS((u32)&_kernel_end);
    u32 free_start = (kernel_end_phys + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1);

    /* Free region: kernel_end to 0x6FFFF (below page tables) */
    for (u32 addr = free_start; addr < 0x70000; addr += PAGE_SIZE) {
        bitmap_clear(addr_to_page(addr));
    }

    /* Free region: 0x76000 to 0x7FFFF (above page tables, below stack) */
    for (u32 addr = 0x76000; addr < STACK_BOTTOM; addr += PAGE_SIZE) {
        bitmap_clear(addr_to_page(addr));
    }

    /* Free extended memory: 1MB to 16MB */
    for (u32 addr = 0x100000; addr < PMM_TOTAL_MEM; addr += PAGE_SIZE) {
        bitmap_clear(addr_to_page(addr));
    }
}

u32 pmm_alloc(void) {
    for (u32 i = 0; i < BITMAP_SIZE; i++) {
        /* Skip if all 32 pages in this group are used */
        if (bitmap[i] == 0xFFFFFFFF)
            continue;

        /* Find the first free bit */
        for (u32 bit = 0; bit < 32; bit++) {
            if (!(bitmap[i] & (1 << bit))) {
                u32 page = i * 32 + bit;
                if (page >= PMM_TOTAL_PAGES)
                    return 0;
                bitmap_set(page);
                return page * PAGE_SIZE;
            }
        }
    }
    return 0;  /* No free pages */
}

void pmm_free(u32 phys_addr) {
    u32 page = addr_to_page(phys_addr);
    if (page > 0 && page < PMM_TOTAL_PAGES) {
        bitmap_clear(page);
    }
}

void pmm_mark_used(u32 phys_addr) {
    u32 page = addr_to_page(phys_addr);
    if (page < PMM_TOTAL_PAGES) {
        bitmap_set(page);
    }
}

u32 pmm_is_free(u32 phys_addr) {
    u32 page = addr_to_page(phys_addr);
    if (page >= PMM_TOTAL_PAGES)
        return 0;
    return !bitmap_test(page);
}

u32 pmm_free_pages(void) {
    u32 count = 0;
    for (u32 i = 0; i < PMM_TOTAL_PAGES; i++) {
        if (!bitmap_test(i))
            count++;
    }
    return count;
}

u32 pmm_used_pages(void) {
    return PMM_TOTAL_PAGES - pmm_free_pages();
}
