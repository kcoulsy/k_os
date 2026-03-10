/*
 * paging.c - Core paging functions
 *
 * Manages page tables and address translation.
 * Kernel runs with paging enabled using the bootstrap page directory.
 */

#include "paging.h"
#include "pmm.h"
#include "port.h"

/* Reference to bootstrap page directory (defined in paging_boot.asm) */
extern page_dir_t *kernel_page_dir;
extern u32 kernel_page_dir_phys;

/* External references for printing */
extern void print(const char *str, char color);
extern void print_hex(u32 value, char color);

#define VGA_WHITE   0xF
#define VGA_LTRED   0xC

/* Flag to track if paging is fully initialized */
static int paging_ready = 0;

/*
 * Initialize paging subsystem.
 * Called after bootstrap assembly has enabled paging.
 */
void paging_init(void) {
    /* Verify we're in higher half by checking a pointer */
    if ((u32)kernel_page_dir < KERNEL_VIRTUAL_BASE) {
        print("ERROR: Paging not properly initialized!\n", VGA_LTRED);
        return;
    }
    
    /* Mark paging as ready */
    paging_ready = 1;
    
    /* Page fault handler is registered in idt_init() */
}

/*
 * Create a page table entry for a physical frame.
 */
static page_entry_t make_entry(u32 phys_addr, u32 flags) {
    return (phys_addr & 0xFFFFF000) | (flags & 0xFFF);
}

/*
 * Get the physical address from a page entry.
 */
static u32 get_frame(page_entry_t entry) {
    return entry & 0xFFFFF000;
}

/*
 * Check if a page entry is present.
 */
static int is_present(page_entry_t entry) {
    return entry & PAGE_PRESENT;
}

/*
 * Allocate a page table (4KB, page-aligned).
 */
static page_table_t *alloc_page_table(void) {
    u32 phys = pmm_alloc();
    if (phys == 0) return NULL;
    
    /* Get virtual address - we use simple offset mapping for now */
    page_table_t *virt = (page_table_t *)(phys + KERNEL_VIRTUAL_BASE);
    
    /* Clear the page table */
    for (int i = 0; i < 1024; i++) {
        virt->entries[i] = 0;
    }
    
    return virt;
}

/*
 * Map a 4KB page: virtual address -> physical address.
 * Returns 0 on success, -1 on failure.
 */
int paging_map_page(u32 virt, u32 phys, u32 flags) {
    if (!paging_ready) return -1;
    
    u32 pd_idx = PD_INDEX(virt);
    u32 pt_idx = PT_INDEX(virt);
    
    /* Get or create page table */
    page_entry_t *pde = &kernel_page_dir->entries[pd_idx];
    page_table_t *pt;
    
    if (!is_present(*pde)) {
        /* Need to allocate a new page table */
        u32 pt_phys = pmm_alloc();
        if (pt_phys == 0) return -1;
        
        *pde = make_entry(pt_phys, PAGE_PRESENT | PAGE_RW);
        pt = (page_table_t *)(pt_phys + KERNEL_VIRTUAL_BASE);
        
        /* Clear the new page table */
        for (int i = 0; i < 1024; i++) {
            pt->entries[i] = 0;
        }
    } else {
        u32 pt_phys = get_frame(*pde);
        pt = (page_table_t *)(pt_phys + KERNEL_VIRTUAL_BASE);
    }
    
    /* Set the page table entry */
    pt->entries[pt_idx] = make_entry(phys, flags | PAGE_PRESENT);
    
    /* Invalidate TLB for this page */
    paging_invalidate_tlb(virt);
    
    return 0;
}

/*
 * Unmap a page.
 */
void paging_unmap_page(u32 virt) {
    if (!paging_ready) return;
    
    u32 pd_idx = PD_INDEX(virt);
    u32 pt_idx = PT_INDEX(virt);
    
    page_entry_t *pde = &kernel_page_dir->entries[pd_idx];
    if (!is_present(*pde)) return;
    
    u32 pt_phys = get_frame(*pde);
    page_table_t *pt = (page_table_t *)(pt_phys + KERNEL_VIRTUAL_BASE);
    
    /* Clear the entry */
    pt->entries[pt_idx] = 0;
    
    /* Invalidate TLB */
    paging_invalidate_tlb(virt);
}

/*
 * Check if a virtual address is mapped.
 */
int paging_is_mapped(u32 virt) {
    if (!paging_ready) return 0;
    
    u32 pd_idx = PD_INDEX(virt);
    u32 pt_idx = PT_INDEX(virt);
    
    page_entry_t pde = kernel_page_dir->entries[pd_idx];
    if (!is_present(pde)) return 0;
    
    u32 pt_phys = get_frame(pde);
    page_table_t *pt = (page_table_t *)(pt_phys + KERNEL_VIRTUAL_BASE);
    
    return is_present(pt->entries[pt_idx]);
}

/*
 * Get the physical address for a virtual address (page walk).
 * Returns 0 if not mapped.
 */
u32 paging_get_physical(u32 virt) {
    if (!paging_ready) return 0;
    
    u32 pd_idx = PD_INDEX(virt);
    u32 pt_idx = PT_INDEX(virt);
    
    page_entry_t pde = kernel_page_dir->entries[pd_idx];
    if (!is_present(pde)) return 0;
    
    u32 pt_phys = get_frame(pde);
    page_table_t *pt = (page_table_t *)(pt_phys + KERNEL_VIRTUAL_BASE);
    
    page_entry_t pte = pt->entries[pt_idx];
    if (!is_present(pte)) return 0;
    
    /* Get frame address + offset within page */
    return get_frame(pte) | (virt & 0xFFF);
}

/*
 * Map a 4MB region using a 4MB page (requires PSE).
 * Simpler and faster for kernel code/data.
 */
int paging_map_4mb(u32 virt, u32 phys, u32 flags) {
    if (!paging_ready) return -1;
    
    u32 pd_idx = PD_INDEX(virt);
    
    /* 4MB page: set page_size bit, no page table needed */
    kernel_page_dir->entries[pd_idx] = make_entry(phys, flags | PAGE_4MB | PAGE_PRESENT);
    
    /* Flush TLB for entire 4MB region */
    paging_flush_tlb();
    
    return 0;
}

/*
 * Allocate and initialize a new page directory.
 * Returns virtual address, or NULL on failure.
 */
page_dir_t *paging_create_dir(void) {
    /* Allocate physical page for directory */
    u32 phys = pmm_alloc();
    if (phys == 0) return NULL;
    
    /* Get virtual address */
    page_dir_t *dir = (page_dir_t *)(phys + KERNEL_VIRTUAL_BASE);
    
    /* Clear all entries */
    for (int i = 0; i < 1024; i++) {
        dir->entries[i] = 0;
    }
    
    /* Copy kernel mappings (768-1023) from kernel directory */
    /* This ensures all processes share the same kernel space */
    for (int i = 768; i < 1024; i++) {
        dir->entries[i] = kernel_page_dir->entries[i];
    }
    
    return dir;
}

/*
 * Free a page directory and all its page tables.
 */
void paging_destroy_dir(page_dir_t *dir) {
    if (!dir) return;
    
    u32 dir_phys = (u32)dir - KERNEL_VIRTUAL_BASE;
    
    /* Free all user page tables (0-767), but NOT kernel tables */
    for (int i = 0; i < 768; i++) {
        if (is_present(dir->entries[i])) {
            u32 pt_phys = get_frame(dir->entries[i]);
            pmm_free(pt_phys);
        }
    }
    
    /* Free the directory itself */
    pmm_free(dir_phys);
}

/*
 * Switch to a different page directory.
 * Used for context switching between processes.
 */
void paging_switch_dir(page_dir_t *dir) {
    if (!dir) return;
    
    u32 phys = (u32)dir - KERNEL_VIRTUAL_BASE;
    __asm__ volatile("mov %0, %%cr3" : : "r"(phys));
}
