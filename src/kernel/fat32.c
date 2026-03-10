/*
 * fat32.c - FAT32 filesystem driver implementation
 */

#include "fat32.h"
#include "block.h"
#include "memory.h"

/* FAT32 EBPB structure */
typedef struct {
    u8 jmp[3];
    char oem[8];
    u16 bytes_per_sector;
    u8 sectors_per_cluster;
    u16 reserved_sectors;
    u8 fat_count;
    u16 root_entries;       /* 0 for FAT32 */
    u16 total_sectors_16;   /* 0 for FAT32 */
    u8 media_type;
    u16 sectors_per_fat_16; /* 0 for FAT32 */
    u16 sectors_per_track;
    u16 head_count;
    u32 hidden_sectors;
    u32 total_sectors_32;
    /* FAT32 EBPB */
    u32 sectors_per_fat_32;
    u16 flags;
    u16 version;
    u32 root_cluster;
    u16 fsinfo_sector;
    u16 backup_boot_sector;
    u8 reserved[12];
    u8 drive_number;
    u8 reserved1;
    u8 boot_signature;
    u32 volume_id;
    char volume_label[11];
    char fs_type[8];
} __attribute__((packed)) fat32_bpb_t;

static u8 sector_buffer[FAT32_SECTOR_SIZE];
static u8 cluster_buffer[32 * 512];  /* Max 32 sectors per cluster */

int fat32_init(fat32_fs_t *fs, u32 partition_start) {
    fs->partition_start = partition_start;
    
    /* Read BPB */
    if (block_read(partition_start, sector_buffer) != BLOCK_OK) {
        return FAT32_ERROR;
    }
    
    fat32_bpb_t *bpb = (fat32_bpb_t *)sector_buffer;
    
    /* Validate FAT32 signature */
    if (bpb->bytes_per_sector != 512) {
        return FAT32_ERROR;
    }
    
    /* Parse BPB */
    fs->sectors_per_cluster = bpb->sectors_per_cluster;
    fs->reserved_sectors = bpb->reserved_sectors;
    fs->fat_count = bpb->fat_count;
    fs->sectors_per_fat = bpb->sectors_per_fat_32;
    fs->root_cluster = bpb->root_cluster;
    fs->total_sectors = bpb->total_sectors_32 ? bpb->total_sectors_32 : bpb->total_sectors_16;
    
    /* Calculate derived values */
    fs->fat_start = partition_start + fs->reserved_sectors;
    fs->data_start = fs->fat_start + (fs->fat_count * fs->sectors_per_fat);
    fs->cluster_size = fs->sectors_per_cluster * 512;
    
    return FAT32_OK;
}

u32 fat32_cluster_to_lba(fat32_fs_t *fs, u32 cluster) {
    if (cluster < 2) return 0;
    return fs->data_start + ((cluster - 2) * fs->sectors_per_cluster);
}

u32 fat32_next_cluster(fat32_fs_t *fs, u32 cluster) {
    if (cluster < 2 || cluster >= 0x0FFFFFF7) {
        return 0x0FFFFFFF;  /* End of chain */
    }
    
    /* FAT entry is 4 bytes, sector has 128 entries */
    u32 fat_offset = cluster * 4;
    u32 fat_sector = fs->fat_start + (fat_offset / 512);
    u32 entry_offset = fat_offset % 512;
    
    if (block_read(fat_sector, sector_buffer) != BLOCK_OK) {
        return 0x0FFFFFFF;
    }
    
    u32 next = *(u32 *)(sector_buffer + entry_offset);
    return next & 0x0FFFFFFF;  /* Mask top 4 bits */
}

u32 fat32_allocate_cluster(fat32_fs_t *fs) {
    /* Scan FAT for free cluster (entry = 0) */
    u32 total_clusters = (fs->total_sectors - fs->data_start) / fs->sectors_per_cluster;
    
    for (u32 cluster = 2; cluster < total_clusters + 2; cluster++) {
        u32 fat_offset = cluster * 4;
        u32 fat_sector = fs->fat_start + (fat_offset / 512);
        u32 entry_offset = fat_offset % 512;
        
        if (block_read(fat_sector, sector_buffer) != BLOCK_OK) {
            continue;
        }
        
        u32 entry = *(u32 *)(sector_buffer + entry_offset);
        if ((entry & 0x0FFFFFFF) == 0) {
            /* Found free cluster - mark as end of chain */
            *(u32 *)(sector_buffer + entry_offset) = 0x0FFFFFFF;
            block_write(fat_sector, sector_buffer);
            return cluster;
        }
    }
    
    return 0;  /* No free clusters */
}

void fat32_free_cluster_chain(fat32_fs_t *fs, u32 start_cluster) {
    u32 cluster = start_cluster;
    
    while (cluster < 0x0FFFFFF7 && cluster >= 2) {
        u32 next = fat32_next_cluster(fs, cluster);
        
        /* Mark as free */
        u32 fat_offset = cluster * 4;
        u32 fat_sector = fs->fat_start + (fat_offset / 512);
        u32 entry_offset = fat_offset % 512;
        
        if (block_read(fat_sector, sector_buffer) == BLOCK_OK) {
            *(u32 *)(sector_buffer + entry_offset) = 0;
            block_write(fat_sector, sector_buffer);
        }
        
        cluster = next;
    }
}

int fat32_link_cluster(fat32_fs_t *fs, u32 cluster, u32 next_cluster) {
    u32 fat_offset = cluster * 4;
    u32 fat_sector = fs->fat_start + (fat_offset / 512);
    u32 entry_offset = fat_offset % 512;
    
    if (block_read(fat_sector, sector_buffer) != BLOCK_OK) {
        return FAT32_ERROR;
    }
    
    *(u32 *)(sector_buffer + entry_offset) = next_cluster;
    
    if (block_write(fat_sector, sector_buffer) != BLOCK_OK) {
        return FAT32_ERROR;
    }
    
    return FAT32_OK;
}

int fat32_read_cluster(fat32_fs_t *fs, u32 cluster, void *buffer) {
    u32 lba = fat32_cluster_to_lba(fs, cluster);
    u8 *buf = (u8 *)buffer;
    
    for (u32 i = 0; i < fs->sectors_per_cluster; i++) {
        if (block_read(lba + i, buf + (i * 512)) != BLOCK_OK) {
            return FAT32_ERROR;
        }
    }
    
    return FAT32_OK;
}

int fat32_write_cluster(fat32_fs_t *fs, u32 cluster, void *buffer) {
    u32 lba = fat32_cluster_to_lba(fs, cluster);
    u8 *buf = (u8 *)buffer;
    
    for (u32 i = 0; i < fs->sectors_per_cluster; i++) {
        if (block_write(lba + i, buf + (i * 512)) != BLOCK_OK) {
            return FAT32_ERROR;
        }
    }
    
    return FAT32_OK;
}

void fat32_name_to_83(const char *name, char *name83) {
    /* Clear to spaces */
    for (int i = 0; i < 11; i++) {
        name83[i] = ' ';
    }
    
    int name_len = 0;
    while (name[name_len] && name[name_len] != '.' && name_len < 8) {
        name_len++;
    }
    
    /* Copy name part (up to 8 chars) */
    for (int i = 0; i < name_len && i < 8; i++) {
        char c = name[i];
        if (c >= 'a' && c <= 'z') {
            c = c - 'a' + 'A';
        }
        name83[i] = c;
    }
    
    /* Find extension */
    const char *ext = name;
    while (*ext && *ext != '.') ext++;
    
    if (*ext == '.') {
        ext++;
        for (int i = 0; i < 3 && ext[i]; i++) {
            char c = ext[i];
            if (c >= 'a' && c <= 'z') {
                c = c - 'a' + 'A';
            }
            name83[8 + i] = c;
        }
    }
}

void fat32_83_to_name(const char *name83, char *name) {
    int i, j = 0;
    
    /* Copy name part */
    for (i = 0; i < 8 && name83[i] != ' '; i++) {
        name[j++] = name83[i];
    }
    
    /* Check for extension */
    if (name83[8] != ' ') {
        name[j++] = '.';
        for (i = 8; i < 11 && name83[i] != ' '; i++) {
            name[j++] = name83[i];
        }
    }
    
    name[j] = '\0';
}

int fat32_find_entry(fat32_fs_t *fs, u32 dir_cluster, const char *name,
                     fat32_dirent_t *entry, u32 *entry_offset) {
    char name83[12];
    fat32_name_to_83(name, name83);
    
    u32 cluster = dir_cluster;
    u32 offset = 0;
    
    while (cluster < 0x0FFFFFF7 && cluster >= 2) {
        /* Read cluster */
        if (fat32_read_cluster(fs, cluster, cluster_buffer) != FAT32_OK) {
            return FAT32_ERROR;
        }
        
        fat32_dirent_t *entries = (fat32_dirent_t *)cluster_buffer;
        u32 entries_per_cluster = fs->cluster_size / sizeof(fat32_dirent_t);
        
        for (u32 i = 0; i < entries_per_cluster; i++) {
            if (entries[i].name[0] == 0x00) {
                /* End of directory */
                return FAT32_NOT_FOUND;
            }
            
            if (entries[i].name[0] == 0xE5) {
                /* Deleted entry */
                offset++;
                continue;
            }
            
            /* Compare 8.3 names */
            int match = 1;
            for (int j = 0; j < 11; j++) {
                if (entries[i].name[j] != name83[j]) {
                    match = 0;
                    break;
                }
            }
            
            if (match) {
                if (entry) {
                    *entry = entries[i];
                }
                if (entry_offset) {
                    *entry_offset = offset;
                }
                return FAT32_OK;
            }
            
            offset++;
        }
        
        cluster = fat32_next_cluster(fs, cluster);
    }
    
    return FAT32_NOT_FOUND;
}

int fat32_create_entry(fat32_fs_t *fs, u32 dir_cluster, const char *name,
                       u8 attr, fat32_dirent_t *entry, u32 *entry_offset) {
    /* Check if entry already exists */
    fat32_dirent_t existing;
    if (fat32_find_entry(fs, dir_cluster, name, &existing, NULL) == FAT32_OK) {
        return FAT32_EXISTS;
    }
    
    char name83[12];
    fat32_name_to_83(name, name83);
    
    /* Find free slot */
    u32 cluster = dir_cluster;
    u32 offset = 0;
    int found = 0;
    u32 found_cluster = 0;
    u32 found_idx = 0;
    
    while (cluster < 0x0FFFFFF7 && cluster >= 2) {
        if (fat32_read_cluster(fs, cluster, cluster_buffer) != FAT32_OK) {
            return FAT32_ERROR;
        }
        
        fat32_dirent_t *entries = (fat32_dirent_t *)cluster_buffer;
        u32 entries_per_cluster = fs->cluster_size / sizeof(fat32_dirent_t);
        
        for (u32 i = 0; i < entries_per_cluster; i++) {
            if (entries[i].name[0] == 0x00 || entries[i].name[0] == 0xE5) {
                /* Found free slot */
                found = 1;
                found_cluster = cluster;
                found_idx = i;
                break;
            }
            offset++;
        }
        
        if (found) break;
        
        u32 next_cluster = fat32_next_cluster(fs, cluster);
        if (next_cluster >= 0x0FFFFFF7) {
            /* Need to extend directory */
            u32 new_cluster = fat32_allocate_cluster(fs);
            if (new_cluster == 0) {
                return FAT32_NO_SPACE;
            }
            
            /* Link new cluster */
            fat32_link_cluster(fs, cluster, new_cluster);
            
            /* Clear new cluster */
            for (int i = 0; i < fs->cluster_size; i++) {
                cluster_buffer[i] = 0;
            }
            fat32_write_cluster(fs, new_cluster, cluster_buffer);
            
            found_cluster = new_cluster;
            found_idx = 0;
            found = 1;
            break;
        }
        
        cluster = next_cluster;
    }
    
    if (!found) {
        return FAT32_NO_SPACE;
    }
    
    /* Create entry */
    fat32_dirent_t new_entry;
    for (int i = 0; i < 11; i++) {
        new_entry.name[i] = name83[i];
    }
    new_entry.attr = attr;
    new_entry.reserved = 0;
    new_entry.create_time_tenths = 0;
    new_entry.create_time = 0;
    new_entry.create_date = 0;
    new_entry.access_date = 0;
    new_entry.cluster_high = 0;
    new_entry.modify_time = 0;
    new_entry.modify_date = 0;
    new_entry.cluster_low = 0;
    new_entry.file_size = 0;
    
    /* Allocate cluster for directories */
    if (attr & FAT32_ATTR_DIRECTORY) {
        u32 new_cluster = fat32_allocate_cluster(fs);
        if (new_cluster == 0) {
            return FAT32_NO_SPACE;
        }
        new_entry.cluster_high = (new_cluster >> 16) & 0xFFFF;
        new_entry.cluster_low = new_cluster & 0xFFFF;
        
        /* Clear directory cluster */
        for (int i = 0; i < fs->cluster_size; i++) {
            cluster_buffer[i] = 0;
        }
        fat32_write_cluster(fs, new_cluster, cluster_buffer);
    }
    
    /* Write entry */
    if (fat32_read_cluster(fs, found_cluster, cluster_buffer) != FAT32_OK) {
        return FAT32_ERROR;
    }
    
    fat32_dirent_t *entries = (fat32_dirent_t *)cluster_buffer;
    entries[found_idx] = new_entry;
    
    if (fat32_write_cluster(fs, found_cluster, cluster_buffer) != FAT32_OK) {
        return FAT32_ERROR;
    }
    
    if (entry) {
        *entry = new_entry;
    }
    if (entry_offset) {
        *entry_offset = offset + found_idx;
    }
    
    return FAT32_OK;
}

int fat32_delete_entry(fat32_fs_t *fs, u32 dir_cluster, const char *name) {
    char name83[12];
    fat32_name_to_83(name, name83);
    
    u32 cluster = dir_cluster;
    
    while (cluster < 0x0FFFFFF7 && cluster >= 2) {
        if (fat32_read_cluster(fs, cluster, cluster_buffer) != FAT32_OK) {
            return FAT32_ERROR;
        }
        
        fat32_dirent_t *entries = (fat32_dirent_t *)cluster_buffer;
        u32 entries_per_cluster = fs->cluster_size / sizeof(fat32_dirent_t);
        
        for (u32 i = 0; i < entries_per_cluster; i++) {
            if (entries[i].name[0] == 0x00) {
                return FAT32_NOT_FOUND;
            }
            
            if (entries[i].name[0] == 0xE5) {
                continue;
            }
            
            /* Compare 8.3 names */
            int match = 1;
            for (int j = 0; j < 11; j++) {
                if (entries[i].name[j] != name83[j]) {
                    match = 0;
                    break;
                }
            }
            
            if (match) {
                /* Free clusters if file/directory */
                if (!(entries[i].attr & FAT32_ATTR_VOLUME_ID)) {
                    u32 file_cluster = entries[i].cluster_low | 
                                       (entries[i].cluster_high << 16);
                    if (file_cluster >= 2) {
                        fat32_free_cluster_chain(fs, file_cluster);
                    }
                }
                
                /* Mark entry as deleted */
                entries[i].name[0] = 0xE5;
                
                if (fat32_write_cluster(fs, cluster, cluster_buffer) != FAT32_OK) {
                    return FAT32_ERROR;
                }
                
                return FAT32_OK;
            }
        }
        
        cluster = fat32_next_cluster(fs, cluster);
    }
    
    return FAT32_NOT_FOUND;
}

int fat32_read_file(fat32_fs_t *fs, u32 start_cluster, u32 offset,
                    void *buffer, u32 size, u32 *bytes_read) {
    u8 *buf = (u8 *)buffer;
    u32 bytes = 0;
    u32 cluster = start_cluster;
    u32 current_offset = 0;
    
    if (start_cluster < 2) {
        if (bytes_read) *bytes_read = 0;
        return FAT32_OK;
    }
    
    while (cluster < 0x0FFFFFF7 && cluster >= 2 && bytes < size) {
        if (current_offset + fs->cluster_size > offset) {
            /* Read this cluster */
            if (fat32_read_cluster(fs, cluster, cluster_buffer) != FAT32_OK) {
                break;
            }
            
            /* Calculate how much to copy */
            u32 cluster_offset = 0;
            if (offset > current_offset) {
                cluster_offset = offset - current_offset;
            }
            
            u32 to_copy = fs->cluster_size - cluster_offset;
            if (to_copy > size - bytes) {
                to_copy = size - bytes;
            }
            
            /* Copy data */
            for (u32 i = 0; i < to_copy; i++) {
                buf[bytes + i] = cluster_buffer[cluster_offset + i];
            }
            
            bytes += to_copy;
        }
        
        current_offset += fs->cluster_size;
        cluster = fat32_next_cluster(fs, cluster);
    }
    
    if (bytes_read) {
        *bytes_read = bytes;
    }
    
    return FAT32_OK;
}

int fat32_write_file(fat32_fs_t *fs, u32 *start_cluster, u32 offset,
                     void *buffer, u32 size, u32 *bytes_written) {
    u8 *buf = (u8 *)buffer;
    u32 bytes = 0;
    u32 cluster = *start_cluster;
    u32 current_offset = 0;
    u32 prev_cluster = 0;
    
    /* Allocate first cluster if needed */
    if (cluster < 2) {
        cluster = fat32_allocate_cluster(fs);
        if (cluster == 0) {
            if (bytes_written) *bytes_written = 0;
            return FAT32_NO_SPACE;
        }
        *start_cluster = cluster;
    }
    
    while (bytes < size) {
        /* Extend file if needed */
        if (cluster >= 0x0FFFFFF7 || cluster < 2) {
            u32 new_cluster = fat32_allocate_cluster(fs);
            if (new_cluster == 0) {
                break;
            }
            
            if (prev_cluster >= 2) {
                fat32_link_cluster(fs, prev_cluster, new_cluster);
            } else {
                *start_cluster = new_cluster;
            }
            
            cluster = new_cluster;
        }
        
        /* Check if we need to write to this cluster */
        if (current_offset + fs->cluster_size > offset) {
            /* Read existing cluster if not fully overwriting */
            if (offset > current_offset || size - bytes < fs->cluster_size) {
                fat32_read_cluster(fs, cluster, cluster_buffer);
            }
            
            /* Calculate write position */
            u32 cluster_offset = 0;
            if (offset > current_offset) {
                cluster_offset = offset - current_offset;
            }
            
            u32 to_write = fs->cluster_size - cluster_offset;
            if (to_write > size - bytes) {
                to_write = size - bytes;
            }
            
            /* Copy data */
            for (u32 i = 0; i < to_write; i++) {
                cluster_buffer[cluster_offset + i] = buf[bytes + i];
            }
            
            /* Write cluster */
            if (fat32_write_cluster(fs, cluster, cluster_buffer) != FAT32_OK) {
                break;
            }
            
            bytes += to_write;
        }
        
        current_offset += fs->cluster_size;
        prev_cluster = cluster;
        cluster = fat32_next_cluster(fs, cluster);
    }
    
    if (bytes_written) {
        *bytes_written = bytes;
    }
    
    return (bytes > 0) ? FAT32_OK : FAT32_ERROR;
}

int fat32_truncate(fat32_fs_t *fs, u32 *start_cluster, u32 new_size) {
    if (new_size == 0) {
        /* Free all clusters */
        if (*start_cluster >= 2) {
            fat32_free_cluster_chain(fs, *start_cluster);
        }
        *start_cluster = 0;
        return FAT32_OK;
    }
    
    /* Calculate how many clusters we need */
    u32 needed_clusters = (new_size + fs->cluster_size - 1) / fs->cluster_size;
    u32 cluster = *start_cluster;
    u32 cluster_count = 0;
    u32 last_cluster = 0;
    
    /* Walk chain and truncate */
    while (cluster < 0x0FFFFFF7 && cluster >= 2) {
        cluster_count++;
        
        if (cluster_count >= needed_clusters) {
            /* Free remaining clusters */
            u32 next = fat32_next_cluster(fs, cluster);
            if (next < 0x0FFFFFF7 && next >= 2) {
                fat32_free_cluster_chain(fs, next);
            }
            /* Mark end of chain */
            fat32_link_cluster(fs, cluster, 0x0FFFFFFF);
            break;
        }
        
        last_cluster = cluster;
        cluster = fat32_next_cluster(fs, cluster);
    }
    
    /* Allocate more if needed */
    while (cluster_count < needed_clusters) {
        u32 new_cluster = fat32_allocate_cluster(fs);
        if (new_cluster == 0) {
            return FAT32_NO_SPACE;
        }
        
        if (last_cluster >= 2) {
            fat32_link_cluster(fs, last_cluster, new_cluster);
        } else {
            *start_cluster = new_cluster;
        }
        
        last_cluster = new_cluster;
        cluster_count++;
    }
    
    return FAT32_OK;
}
