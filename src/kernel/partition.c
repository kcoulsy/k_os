/*
 * partition.c - MBR partition table parser
 */

#include "partition.h"
#include "block.h"

/* MBR layout */
#define MBR_BOOTCODE_SIZE   446
#define MBR_PARTITION_SIZE  16
#define MBR_SIGNATURE       0xAA55

typedef struct {
    u8 bootcode[MBR_BOOTCODE_SIZE];
    u8 partitions[4 * MBR_PARTITION_SIZE];
    u16 signature;
} __attribute__((packed)) mbr_t;

static void parse_partition_entry(u8 *raw, partition_entry_t *entry) {
    entry->bootable = raw[0];
    entry->start_head = raw[1];
    entry->start_sector_cylinder = (raw[3] << 8) | raw[2];
    entry->type = raw[4];
    entry->end_head = raw[5];
    entry->end_sector_cylinder = (raw[7] << 8) | raw[6];
    entry->start_lba = raw[8] | (raw[9] << 8) | (raw[10] << 16) | (raw[11] << 24);
    entry->sector_count = raw[12] | (raw[13] << 8) | (raw[14] << 16) | (raw[15] << 24);
}

int partition_find_fat32(u32 *start_lba, u32 *sector_count) {
    u8 sector[512];
    
    /* Read MBR from sector 0 */
    if (block_read(0, sector) != BLOCK_OK) {
        return -1;
    }
    
    /* Check MBR signature */
    mbr_t *mbr = (mbr_t *)sector;
    if (mbr->signature != MBR_SIGNATURE) {
        return -1;
    }
    
    /* Scan partition table */
    for (int i = 0; i < 4; i++) {
        partition_entry_t entry;
        parse_partition_entry(&mbr->partitions[i * MBR_PARTITION_SIZE], &entry);
        
        if (entry.type == PARTITION_TYPE_FAT32 || entry.type == PARTITION_TYPE_FAT32_LBA) {
            if (start_lba) *start_lba = entry.start_lba;
            if (sector_count) *sector_count = entry.sector_count;
            return 0;
        }
    }
    
    return -1;
}
