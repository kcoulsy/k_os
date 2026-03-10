/*
 * block.h - Block device layer with caching
 *
 * Provides sector-level I/O with a simple LRU cache.
 * Each cache entry holds one 512-byte sector.
 */

#ifndef BLOCK_H
#define BLOCK_H

#include "types.h"

#define BLOCK_SIZE      512
#define CACHE_ENTRIES   64

#define BLOCK_OK        0
#define BLOCK_ERROR     -1

/* Initialize block layer and cache */
void block_init(void);

/* Read a 512-byte sector from disk (uses cache) */
int block_read(u32 lba, void *buffer);

/* Write a 512-byte sector to disk (updates cache) */
int block_write(u32 lba, void *buffer);

/* Flush all dirty cache entries to disk */
void block_flush(void);

/* Invalidate cache entry for a specific LBA */
void block_invalidate(u32 lba);

#endif
