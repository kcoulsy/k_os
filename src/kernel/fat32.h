/*
 * fat32.h - FAT32 filesystem driver
 *
 * Full FAT32 support with read/write/allocate operations.
 * No long filename support (8.3 only).
 */

#ifndef FAT32_H
#define FAT32_H

#include "types.h"

#define FAT32_MAX_FILENAME  12  /* 8.3 format + null */
#define FAT32_SECTOR_SIZE   512

/* Error codes */
#define FAT32_OK            0
#define FAT32_ERROR         -1
#define FAT32_NOT_FOUND     -2
#define FAT32_NO_SPACE      -3
#define FAT32_EXISTS        -4

/* Directory entry attributes */
#define FAT32_ATTR_READ_ONLY    0x01
#define FAT32_ATTR_HIDDEN       0x02
#define FAT32_ATTR_SYSTEM       0x04
#define FAT32_ATTR_VOLUME_ID    0x08
#define FAT32_ATTR_DIRECTORY    0x10
#define FAT32_ATTR_ARCHIVE      0x20
#define FAT32_ATTR_LFN          0x0F

/* Directory entry structure */
typedef struct {
    char name[11];          /* 8.3 filename */
    u8 attr;                /* Attributes */
    u8 reserved;            /* Reserved */
    u8 create_time_tenths;  /* Create time (tenths of sec) */
    u16 create_time;        /* Create time */
    u16 create_date;        /* Create date */
    u16 access_date;        /* Last access date */
    u16 cluster_high;       /* High cluster number */
    u16 modify_time;        /* Last modify time */
    u16 modify_date;        /* Last modify date */
    u16 cluster_low;        /* Low cluster number */
    u32 file_size;          /* File size in bytes */
} __attribute__((packed)) fat32_dirent_t;

/* FAT32 filesystem context */
typedef struct {
    u32 partition_start;    /* First sector of partition */
    
    /* BPB fields */
    u32 sectors_per_cluster;
    u32 reserved_sectors;
    u32 fat_count;
    u32 sectors_per_fat;
    u32 root_cluster;
    u32 total_sectors;
    u32 data_start;
    
    /* Calculated fields */
    u32 fat_start;
    u32 cluster_size;
} fat32_fs_t;

/* Initialize FAT32 filesystem from partition start sector */
int fat32_init(fat32_fs_t *fs, u32 partition_start);

/* Cluster operations */
u32 fat32_cluster_to_lba(fat32_fs_t *fs, u32 cluster);
u32 fat32_next_cluster(fat32_fs_t *fs, u32 cluster);
u32 fat32_allocate_cluster(fat32_fs_t *fs);
void fat32_free_cluster_chain(fat32_fs_t *fs, u32 start_cluster);
int fat32_link_cluster(fat32_fs_t *fs, u32 cluster, u32 next_cluster);

/* Directory operations */
int fat32_read_cluster(fat32_fs_t *fs, u32 cluster, void *buffer);
int fat32_write_cluster(fat32_fs_t *fs, u32 cluster, void *buffer);
int fat32_find_entry(fat32_fs_t *fs, u32 dir_cluster, const char *name, 
                     fat32_dirent_t *entry, u32 *entry_offset);
int fat32_create_entry(fat32_fs_t *fs, u32 dir_cluster, const char *name,
                       u8 attr, fat32_dirent_t *entry, u32 *entry_offset);
int fat32_delete_entry(fat32_fs_t *fs, u32 dir_cluster, const char *name);

/* File operations */
int fat32_read_file(fat32_fs_t *fs, u32 start_cluster, u32 offset, 
                    void *buffer, u32 size, u32 *bytes_read);
int fat32_write_file(fat32_fs_t *fs, u32 *start_cluster, u32 offset,
                     void *buffer, u32 size, u32 *bytes_written);
int fat32_truncate(fat32_fs_t *fs, u32 *start_cluster, u32 new_size);

/* Utility functions */
void fat32_name_to_83(const char *name, char *name83);
void fat32_83_to_name(const char *name83, char *name);

#endif
