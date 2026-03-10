/*
 * block.c - Block device layer with simple LRU cache
 *
 * Caches 64 sectors (32KB) using LRU eviction.
 * Write-through policy for simplicity.
 */

#include "block.h"
#include "ata.h"
#include "memory.h"

/* Cache entry */
typedef struct {
    u32 lba;            /* Sector number */
    u8 data[BLOCK_SIZE]; /* Sector data */
    u8 valid;           /* Entry is valid */
    u8 dirty;           /* Needs write-back */
    u32 access_count;   /* For LRU */
} cache_entry_t;

static cache_entry_t cache[CACHE_ENTRIES];
static u32 access_counter = 0;

void block_init(void) {
    /* Clear cache */
    for (int i = 0; i < CACHE_ENTRIES; i++) {
        cache[i].valid = 0;
        cache[i].dirty = 0;
        cache[i].lba = 0;
        cache[i].access_count = 0;
    }
}

/* Find entry in cache, or -1 if not found */
static int cache_find(u32 lba) {
    for (int i = 0; i < CACHE_ENTRIES; i++) {
        if (cache[i].valid && cache[i].lba == lba) {
            return i;
        }
    }
    return -1;
}

/* Find LRU entry to evict */
static int cache_find_lru(void) {
    int lru_idx = 0;
    u32 min_access = cache[0].access_count;
    
    for (int i = 1; i < CACHE_ENTRIES; i++) {
        if (!cache[i].valid) {
            return i;  /* Use invalid entry first */
        }
        if (cache[i].access_count < min_access) {
            min_access = cache[i].access_count;
            lru_idx = i;
        }
    }
    
    return lru_idx;
}

/* Flush a single cache entry */
static void cache_flush_entry(int idx) {
    if (cache[idx].valid && cache[idx].dirty) {
        ata_write_sectors(cache[idx].lba, 1, cache[idx].data);
        cache[idx].dirty = 0;
    }
}

int block_read(u32 lba, void *buffer) {
    /* Check cache first */
    int idx = cache_find(lba);
    
    if (idx >= 0) {
        /* Cache hit */
        access_counter++;
        cache[idx].access_count = access_counter;
        
        u8 *dest = (u8 *)buffer;
        for (int i = 0; i < BLOCK_SIZE; i++) {
            dest[i] = cache[idx].data[i];
        }
        return BLOCK_OK;
    }
    
    /* Cache miss - read from disk */
    if (ata_read_sectors(lba, 1, buffer) != 0) {
        return BLOCK_ERROR;
    }
    
    /* Find entry to use */
    idx = cache_find_lru();
    
    /* Flush if dirty */
    cache_flush_entry(idx);
    
    /* Store in cache */
    cache[idx].valid = 1;
    cache[idx].dirty = 0;
    cache[idx].lba = lba;
    access_counter++;
    cache[idx].access_count = access_counter;
    
    u8 *src = (u8 *)buffer;
    for (int i = 0; i < BLOCK_SIZE; i++) {
        cache[idx].data[i] = src[i];
    }
    
    return BLOCK_OK;
}

int block_write(u32 lba, void *buffer) {
    /* Check if in cache */
    int idx = cache_find(lba);
    
    if (idx >= 0) {
        /* Update cached copy */
        u8 *src = (u8 *)buffer;
        for (int i = 0; i < BLOCK_SIZE; i++) {
            cache[idx].data[i] = src[i];
        }
        cache[idx].dirty = 1;
        access_counter++;
        cache[idx].access_count = access_counter;
    }
    
    /* Write through to disk */
    if (ata_write_sectors(lba, 1, buffer) != 0) {
        return BLOCK_ERROR;
    }
    
    return BLOCK_OK;
}

void block_flush(void) {
    for (int i = 0; i < CACHE_ENTRIES; i++) {
        cache_flush_entry(i);
    }
}

void block_invalidate(u32 lba) {
    int idx = cache_find(lba);
    if (idx >= 0) {
        cache[idx].valid = 0;
    }
}
