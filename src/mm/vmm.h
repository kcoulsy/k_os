/*
 * vmm.h - Virtual Memory Manager
 *
 * Higher-level virtual memory allocation on top of paging.
 */

#ifndef VMM_H
#define VMM_H

#include "types.h"

/* Initialize VMM - call after paging_init() */
void vmm_init(void);

/* Allocate contiguous virtual pages (no physical backing yet) */
void *vmm_alloc_pages(u32 num_pages);

/* Free virtual pages */
void vmm_free_pages(void *virt, u32 num_pages);

/* Allocate virtual pages AND map physical pages to them */
void *vmm_alloc_and_map(u32 num_pages, u32 flags);

/* Free virtual memory and unmap/release physical pages */
void vmm_free_and_unmap(void *virt, u32 num_pages);

/* Statistics */
u32 vmm_free_pages_count(void);
u32 vmm_used_pages_count(void);

#endif
