/*
 * paging.h - x86 paging structures and constants
 *
 * x86 paging uses a two-level hierarchy:
 *   - Page Directory (1024 entries, each covering 4MB)
 *   - Page Tables (1024 entries each, each covering 4KB)
 *
 * With 4MB pages (PSE), we can skip page tables for the kernel region.
 *
 * Virtual memory layout (higher half kernel):
 *   0x00000000 - 0xBFFFFFFF : User space (3GB)
 *   0xC0000000 - 0xFFFFFFFF : Kernel space (1GB)
 *
 * Kernel mapping (using 4MB pages for simplicity):
 *   0xC0000000 - 0xC03FFFFF : First 4MB (kernel code + data + VGA)
 *   0xC0400000 - 0xC07FFFFF : Next 4MB (kernel heap, etc.)
 */

#ifndef PAGING_H
#define PAGING_H

#include "types.h"
#include "idt.h"

/* Page flags - can be OR'd together */
#define PAGE_PRESENT    0x001   /* Page is present in memory */
#define PAGE_RW         0x002   /* Read/Write (0 = read-only) */
#define PAGE_USER       0x004   /* User accessible (0 = supervisor only) */
#define PAGE_PWT        0x008   /* Page write-through */
#define PAGE_PCD        0x010   /* Page cache disable */
#define PAGE_ACCESSED   0x020   /* CPU sets this on access */
#define PAGE_DIRTY      0x040   /* CPU sets this on write */
#define PAGE_4MB        0x080   /* 4MB page (in PDE only) */
#define PAGE_GLOBAL     0x100   /* Global page (not flushed on context switch) */

/* Page directory/table entry is a 32-bit value */
typedef u32 page_entry_t;

/* Page directory - 1024 entries, must be 4KB aligned */
typedef struct {
    page_entry_t entries[1024];
} __attribute__((aligned(4096))) page_dir_t;

/* Page table - 1024 entries, must be 4KB aligned */
typedef struct {
    page_entry_t entries[1024];
} __attribute__((aligned(4096))) page_table_t;

/* Virtual memory layout constants */
#define KERNEL_VIRTUAL_BASE     0xC0000000
#define KERNEL_HEAP_START       0xC1000000
#define KERNEL_HEAP_END         0xC8000000
#define VGA_VIRTUAL_ADDR        0xC00B8000

/* Convert between physical and virtual addresses */
#define PHYS_TO_VIRT(addr)      ((u32)(addr) + KERNEL_VIRTUAL_BASE)
#define VIRT_TO_PHYS(addr)      ((u32)(addr) - KERNEL_VIRTUAL_BASE)

/* Get page directory/table indices from virtual address */
#define PD_INDEX(addr)          (((u32)(addr) >> 22) & 0x3FF)
#define PT_INDEX(addr)          (((u32)(addr) >> 12) & 0x3FF)

/* Get page-aligned address */
#define PAGE_ALIGN_DOWN(addr)   ((u32)(addr) & ~(PAGE_SIZE - 1))
#define PAGE_ALIGN_UP(addr)     (((u32)(addr) + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1))

/* External references to page directory (defined in assembly) */
extern page_dir_t *kernel_page_dir;     /* Virtual address in higher half */
extern u32 kernel_page_dir_phys;        /* Physical address for CR3 */

/* Initialize paging - called after bootstrap assembly sets it up */
void paging_init(void);

/* Map a 4KB page (virtual -> physical) */
int paging_map_page(u32 virt, u32 phys, u32 flags);

/* Unmap a page */
void paging_unmap_page(u32 virt);

/* Map a 4MB region (for kernel) */
int paging_map_4mb(u32 virt, u32 phys, u32 flags);

/* Get physical address for virtual address (page walk) */
u32 paging_get_physical(u32 virt);

/* Check if page is mapped */
int paging_is_mapped(u32 virt);

/* Switch to a different page directory (for process switching) */
void paging_switch_dir(page_dir_t *dir);

/* Invalidate TLB entry for address */
static inline void paging_invalidate_tlb(u32 virt) {
    __asm__ volatile("invlpg (%0)" : : "r"(virt) : "memory");
}

/* Flush entire TLB by reloading CR3 */
static inline void paging_flush_tlb(void) {
    u32 cr3;
    __asm__ volatile("mov %%cr3, %0" : "=r"(cr3));
    __asm__ volatile("mov %0, %%cr3" : : "r"(cr3));
}

/* Page fault handler */
void page_fault_handler(registers_t *regs);

#endif
