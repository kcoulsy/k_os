/*
 * vmm.c - Virtual Memory Manager
 *
 * Manages the kernel's virtual address space on top of the paging system.
 * Provides higher-level allocation primitives that work with virtual addresses.
 */

#include "vmm.h"
#include "paging.h"
#include "pmm.h"

/* Simple bitmap for tracking virtual pages in kernel heap region
 * Kernel heap: 0xC1000000 - 0xC8000000 (112MB = 28672 pages)
 * For simplicity, we track 8192 pages (32MB) initially */
#define VMM_MAX_PAGES 8192
static u8 vmm_bitmap[VMM_MAX_PAGES / 8];

#define VMM_BASE_ADDR KERNEL_HEAP_START

/* Check if bit is set in bitmap */
static int vmm_bitmap_test(u32 page_idx) {
    return (vmm_bitmap[page_idx / 8] >> (page_idx % 8)) & 1;
}

/* Set bit in bitmap */
static void vmm_bitmap_set(u32 page_idx) {
    vmm_bitmap[page_idx / 8] |= (1 << (page_idx % 8));
}

/* Clear bit in bitmap */
static void vmm_bitmap_clear(u32 page_idx) {
    vmm_bitmap[page_idx / 8] &= ~(1 << (page_idx % 8));
}

/* Initialize VMM */
void vmm_init(void) {
    /* Clear bitmap - all pages initially free */
    for (u32 i = 0; i < sizeof(vmm_bitmap); i++) {
        vmm_bitmap[i] = 0;
    }
}

/*
 * Allocate contiguous virtual pages.
 * Returns virtual address, or NULL on failure.
 */
void *vmm_alloc_pages(u32 num_pages) {
    if (num_pages == 0) return NULL;
    
    /* Search for contiguous free pages */
    u32 start_idx = 0;
    u32 found = 0;
    
    for (u32 i = 0; i < VMM_MAX_PAGES; i++) {
        if (!vmm_bitmap_test(i)) {
            if (found == 0) start_idx = i;
            found++;
            if (found >= num_pages) break;
        } else {
            found = 0;
        }
    }
    
    if (found < num_pages) return NULL;  /* Not enough contiguous space */
    
    /* Mark pages as allocated */
    for (u32 i = 0; i < num_pages; i++) {
        vmm_bitmap_set(start_idx + i);
    }
    
    /* Return virtual address */
    return (void *)(VMM_BASE_ADDR + (start_idx * PAGE_SIZE));
}

/*
 * Free virtual pages (mark as free, but don't unmap physical pages yet)
 */
void vmm_free_pages(void *virt, u32 num_pages) {
    if (!virt || num_pages == 0) return;
    
    u32 addr = (u32)virt;
    if (addr < VMM_BASE_ADDR) return;
    
    u32 start_idx = (addr - VMM_BASE_ADDR) / PAGE_SIZE;
    
    for (u32 i = 0; i < num_pages; i++) {
        vmm_bitmap_clear(start_idx + i);
    }
}

/*
 * Allocate and map physical pages to virtual address.
 * This is the main allocation function for the kernel heap.
 */
void *vmm_alloc_and_map(u32 num_pages, u32 flags) {
    if (num_pages == 0) return NULL;
    
    /* Allocate virtual address space */
    void *virt = vmm_alloc_pages(num_pages);
    if (!virt) return NULL;
    
    /* Allocate and map physical pages */
    u32 virt_addr = (u32)virt;
    for (u32 i = 0; i < num_pages; i++) {
        u32 phys = pmm_alloc();
        if (phys == 0) {
            /* Rollback on failure */
            for (u32 j = 0; j < i; j++) {
                paging_unmap_page(virt_addr + (j * PAGE_SIZE));
            }
            vmm_free_pages(virt, num_pages);
            return NULL;
        }
        
        if (paging_map_page(virt_addr + (i * PAGE_SIZE), phys, flags) != 0) {
            /* Rollback on failure */
            pmm_free(phys);
            for (u32 j = 0; j < i; j++) {
                u32 p = paging_get_physical(virt_addr + (j * PAGE_SIZE));
                if (p) pmm_free(p & 0xFFFFF000);
                paging_unmap_page(virt_addr + (j * PAGE_SIZE));
            }
            vmm_free_pages(virt, num_pages);
            return NULL;
        }
    }
    
    return virt;
}

/*
 * Free virtual memory and return physical pages to PMM.
 */
void vmm_free_and_unmap(void *virt, u32 num_pages) {
    if (!virt || num_pages == 0) return;
    
    u32 virt_addr = (u32)virt;
    
    /* Free physical pages and unmap */
    for (u32 i = 0; i < num_pages; i++) {
        u32 phys = paging_get_physical(virt_addr + (i * PAGE_SIZE));
        if (phys) {
            pmm_free(phys & 0xFFFFF000);
        }
        paging_unmap_page(virt_addr + (i * PAGE_SIZE));
    }
    
    /* Mark virtual pages as free */
    vmm_free_pages(virt, num_pages);
}

/*
 * Get virtual memory statistics.
 */
u32 vmm_free_pages_count(void) {
    u32 count = 0;
    for (u32 i = 0; i < VMM_MAX_PAGES; i++) {
        if (!vmm_bitmap_test(i)) count++;
    }
    return count;
}

u32 vmm_used_pages_count(void) {
    u32 count = 0;
    for (u32 i = 0; i < VMM_MAX_PAGES; i++) {
        if (vmm_bitmap_test(i)) count++;
    }
    return count;
}
