/*
 * vfs.c - Virtual File System implementation
 *
 * Provides file/directory operations on top of FAT32.
 * Single mount point (root) for simplicity.
 */

#include "vfs.h"
#include "fat32.h"
#include "partition.h"
#include "block.h"
#include "ata.h"
#include "memory.h"

static fat32_fs_t fat32_fs;
static vfs_fd_t fd_table[VFS_MAX_OPEN_FILES];
static int vfs_initialized = 0;

/* Get parent directory path from full path */
static void get_parent_path(const char *path, char *parent) {
    int len = 0;
    while (path[len]) len++;
    
    /* Find last slash */
    while (len > 0 && path[len - 1] != '/') {
        len--;
    }
    
    if (len == 0) {
        parent[0] = '/';
        parent[1] = '\0';
    } else {
        for (int i = 0; i < len; i++) {
            parent[i] = path[i];
        }
        parent[len] = '\0';
    }
}

/* Get filename from path */
static void get_filename(const char *path, char *filename) {
    int len = 0;
    while (path[len]) len++;
    
    /* Find last slash */
    int last_slash = -1;
    for (int i = 0; i < len; i++) {
        if (path[i] == '/') {
            last_slash = i;
        }
    }
    
    int j = 0;
    for (int i = last_slash + 1; i < len && j < 31; i++, j++) {
        filename[j] = path[i];
    }
    filename[j] = '\0';
}

/* Resolve path to cluster number */
static int resolve_path(const char *path, u32 *cluster, int *is_dir) {
    if (!vfs_initialized) {
        return -1;
    }
    
    /* Start at root */
    u32 current_cluster = fat32_fs.root_cluster;
    int is_directory = 1;
    
    if (path[0] == '/' && path[1] == '\0') {
        /* Root directory */
        *cluster = current_cluster;
        *is_dir = 1;
        return 0;
    }
    
    /* Skip leading slash */
    const char *p = path;
    if (*p == '/') p++;
    
    char component[32];
    int comp_idx = 0;
    
    while (*p) {
        /* Build path component */
        comp_idx = 0;
        while (*p && *p != '/' && comp_idx < 31) {
            component[comp_idx++] = *p++;
        }
        component[comp_idx] = '\0';
        
        if (comp_idx == 0) {
            /* Skip multiple slashes */
            if (*p == '/') p++;
            continue;
        }
        
        /* Look up component in current directory */
        fat32_dirent_t entry;
        int result = fat32_find_entry(&fat32_fs, current_cluster, component, &entry, NULL);
        
        if (result != FAT32_OK) {
            return -1;  /* Path component not found */
        }
        
        current_cluster = entry.cluster_low | (entry.cluster_high << 16);
        is_directory = (entry.attr & FAT32_ATTR_DIRECTORY) ? 1 : 0;
        
        /* Move past slash */
        if (*p == '/') p++;
    }
    
    *cluster = current_cluster;
    *is_dir = is_directory;
    return 0;
}

int vfs_init(void) {
    if (vfs_initialized) {
        return 0;
    }
    
    /* Initialize block layer */
    block_init();
    
    /* Initialize ATA */
    ata_init();
    
    /* Find FAT32 partition */
    u32 partition_start;
    if (partition_find_fat32(&partition_start, NULL) != 0) {
        return -1;
    }
    
    /* Initialize FAT32 */
    if (fat32_init(&fat32_fs, partition_start) != FAT32_OK) {
        return -1;
    }
    
    /* Clear file descriptor table */
    for (int i = 0; i < VFS_MAX_OPEN_FILES; i++) {
        fd_table[i].used = 0;
    }
    
    vfs_initialized = 1;
    return 0;
}

int vfs_open(const char *path, int flags) {
    if (!vfs_initialized) return -1;
    
    /* Find free file descriptor */
    int fd = -1;
    for (int i = 0; i < VFS_MAX_OPEN_FILES; i++) {
        if (!fd_table[i].used) {
            fd = i;
            break;
        }
    }
    
    if (fd < 0) {
        return -1;  /* No free fds */
    }
    
    /* Resolve path */
    u32 dir_cluster;
    int is_dir;
    char parent_path[VFS_MAX_PATH_LEN];
    char filename[32];
    
    get_parent_path(path, parent_path);
    get_filename(path, filename);
    
    if (resolve_path(parent_path, &dir_cluster, &is_dir) != 0 || !is_dir) {
        return -1;
    }
    
    /* Look for existing file */
    fat32_dirent_t entry;
    u32 entry_offset;
    int result = fat32_find_entry(&fat32_fs, dir_cluster, filename, &entry, &entry_offset);
    
    if (result == FAT32_NOT_FOUND) {
        /* File doesn't exist */
        if (!(flags & VFS_O_CREAT)) {
            return -1;
        }
        
        /* Create new file */
        result = fat32_create_entry(&fat32_fs, dir_cluster, filename, 
                                   FAT32_ATTR_ARCHIVE, &entry, &entry_offset);
        if (result != FAT32_OK) {
            return -1;
        }
    } else if (result != FAT32_OK) {
        return -1;
    }
    
    /* Check if trying to open directory */
    if (entry.attr & FAT32_ATTR_DIRECTORY) {
        if (!(flags & VFS_O_RDONLY) || (flags & (VFS_O_WRONLY | VFS_O_RDWR))) {
            return -1;  /* Can't write to directory */
        }
    }
    
    /* Truncate if requested */
    if (flags & VFS_O_TRUNC) {
        u32 cluster = entry.cluster_low | (entry.cluster_high << 16);
        if (cluster >= 2) {
            fat32_free_cluster_chain(&fat32_fs, cluster);
        }
        entry.cluster_low = 0;
        entry.cluster_high = 0;
        entry.file_size = 0;
        
        /* Update directory entry */
        /* (Would need to re-read cluster and update entry) */
    }
    
    /* Setup file descriptor */
    fd_table[fd].used = 1;
    fd_table[fd].cluster = entry.cluster_low | (entry.cluster_high << 16);
    fd_table[fd].position = (flags & VFS_O_APPEND) ? entry.file_size : 0;
    fd_table[fd].size = entry.file_size;
    fd_table[fd].dir_cluster = dir_cluster;
    fd_table[fd].dir_entry_offset = entry_offset;
    fd_table[fd].flags = flags;
    
    /* Copy path */
    int i = 0;
    while (path[i] && i < VFS_MAX_PATH_LEN - 1) {
        fd_table[fd].path[i] = path[i];
        i++;
    }
    fd_table[fd].path[i] = '\0';
    
    return fd;
}

void vfs_close(int fd) {
    if (fd < 0 || fd >= VFS_MAX_OPEN_FILES || !fd_table[fd].used) {
        return;
    }
    
    /* Flush any pending writes */
    block_flush();
    
    fd_table[fd].used = 0;
}

int vfs_read(int fd, void *buffer, u32 size) {
    if (fd < 0 || fd >= VFS_MAX_OPEN_FILES || !fd_table[fd].used) {
        return -1;
    }
    
    vfs_fd_t *file = &fd_table[fd];
    
    /* Can't read if write-only */
    if ((file->flags & 0x03) == VFS_O_WRONLY) {
        return -1;
    }
    
    /* Don't read past end of file */
    if (file->position >= file->size) {
        return 0;
    }
    
    if (file->position + size > file->size) {
        size = file->size - file->position;
    }
    
    u32 bytes_read;
    if (fat32_read_file(&fat32_fs, file->cluster, file->position, 
                       buffer, size, &bytes_read) != FAT32_OK) {
        return -1;
    }
    
    file->position += bytes_read;
    return bytes_read;
}

int vfs_write(int fd, void *buffer, u32 size) {
    if (fd < 0 || fd >= VFS_MAX_OPEN_FILES || !fd_table[fd].used) {
        return -1;
    }
    
    vfs_fd_t *file = &fd_table[fd];
    
    /* Can't write if read-only */
    if ((file->flags & 0x03) == VFS_O_RDONLY && !(file->flags & VFS_O_RDWR)) {
        return -1;
    }
    
    u32 bytes_written;
    if (fat32_write_file(&fat32_fs, &file->cluster, file->position,
                        buffer, size, &bytes_written) != FAT32_OK) {
        return -1;
    }
    
    file->position += bytes_written;
    if (file->position > file->size) {
        file->size = file->position;
        
        /* Update directory entry with new size */
        /* (Simplified - would need to re-read cluster and update entry) */
    }
    
    return bytes_written;
}

s32 vfs_seek(int fd, s32 offset, int whence) {
    if (fd < 0 || fd >= VFS_MAX_OPEN_FILES || !fd_table[fd].used) {
        return -1;
    }
    
    vfs_fd_t *file = &fd_table[fd];
    s32 new_pos;
    
    switch (whence) {
        case VFS_SEEK_SET:
            new_pos = offset;
            break;
        case VFS_SEEK_CUR:
            new_pos = file->position + offset;
            break;
        case VFS_SEEK_END:
            new_pos = file->size + offset;
            break;
        default:
            return -1;
    }
    
    if (new_pos < 0) {
        new_pos = 0;
    }
    
    file->position = new_pos;
    return new_pos;
}

s32 vfs_tell(int fd) {
    if (fd < 0 || fd >= VFS_MAX_OPEN_FILES || !fd_table[fd].used) {
        return -1;
    }
    
    return fd_table[fd].position;
}

int vfs_mkdir(const char *path) {
    if (!vfs_initialized) return -1;
    
    char parent_path[VFS_MAX_PATH_LEN];
    char dirname[32];
    
    get_parent_path(path, parent_path);
    get_filename(path, dirname);
    
    u32 parent_cluster;
    int is_dir;
    if (resolve_path(parent_path, &parent_cluster, &is_dir) != 0 || !is_dir) {
        return -1;
    }
    
    fat32_dirent_t entry;
    if (fat32_create_entry(&fat32_fs, parent_cluster, dirname,
                          FAT32_ATTR_DIRECTORY, &entry, NULL) != FAT32_OK) {
        return -1;
    }
    
    return 0;
}

int vfs_rmdir(const char *path) {
    if (!vfs_initialized) return -1;
    
    u32 cluster;
    int is_dir;
    if (resolve_path(path, &cluster, &is_dir) != 0 || !is_dir) {
        return -1;
    }
    
    /* Check if directory is empty */
    /* (Simplified - would need to iterate entries) */
    
    char parent_path[VFS_MAX_PATH_LEN];
    char dirname[32];
    
    get_parent_path(path, parent_path);
    get_filename(path, dirname);
    
    u32 parent_cluster;
    if (resolve_path(parent_path, &parent_cluster, &is_dir) != 0) {
        return -1;
    }
    
    if (fat32_delete_entry(&fat32_fs, parent_cluster, dirname) != FAT32_OK) {
        return -1;
    }
    
    return 0;
}

int vfs_opendir(const char *path) {
    if (!vfs_initialized) return -1;

    /* Resolve the directory path to a cluster */
    u32 cluster;
    int is_dir;
    if (resolve_path(path, &cluster, &is_dir) != 0 || !is_dir) {
        return -1;
    }

    /* Find free file descriptor */
    int fd = -1;
    for (int i = 0; i < VFS_MAX_OPEN_FILES; i++) {
        if (!fd_table[i].used) {
            fd = i;
            break;
        }
    }
    if (fd < 0) return -1;

    fd_table[fd].used = 1;
    fd_table[fd].cluster = cluster;
    fd_table[fd].position = 0;   /* dirent slot index */
    fd_table[fd].size = 0;
    fd_table[fd].dir_cluster = cluster;
    fd_table[fd].dir_entry_offset = 0;
    fd_table[fd].flags = VFS_O_RDONLY;

    int i = 0;
    while (path[i] && i < VFS_MAX_PATH_LEN - 1) {
        fd_table[fd].path[i] = path[i];
        i++;
    }
    fd_table[fd].path[i] = '\0';

    return fd;
}

static u8 readdir_buf[32 * 512];

int vfs_readdir(int fd, vfs_dirent_t *entry) {
    if (fd < 0 || fd >= VFS_MAX_OPEN_FILES || !fd_table[fd].used || !entry) {
        return -1;
    }

    vfs_fd_t *dir = &fd_table[fd];
    u32 entries_per_cluster = fat32_fs.cluster_size / sizeof(fat32_dirent_t);

    /* Walk from the start cluster each time (simple approach) */
    u32 slot = dir->position;
    u32 current_cluster = dir->cluster;

    /* Skip ahead to the right cluster */
    u32 cluster_index = slot / entries_per_cluster;
    for (u32 i = 0; i < cluster_index; i++) {
        current_cluster = fat32_next_cluster(&fat32_fs, current_cluster);
        if (current_cluster >= 0x0FFFFFF8) return -1;
    }

    while (1) {
        /* Read the current cluster */
        if (fat32_read_cluster(&fat32_fs, current_cluster, readdir_buf) != FAT32_OK) {
            return -1;
        }

        fat32_dirent_t *dirents = (fat32_dirent_t *)readdir_buf;
        u32 offset_in_cluster = slot % entries_per_cluster;

        for (u32 i = offset_in_cluster; i < entries_per_cluster; i++, slot++) {
            u8 first = (u8)dirents[i].name[0];

            /* End of directory */
            if (first == 0x00) return -1;

            /* Deleted entry */
            if (first == 0xE5) continue;

            /* LFN entry */
            if (dirents[i].attr == FAT32_ATTR_LFN) continue;

            /* Volume label */
            if (dirents[i].attr & FAT32_ATTR_VOLUME_ID) continue;

            /* Valid entry — fill result */
            fat32_83_to_name(dirents[i].name, entry->name);
            entry->size = dirents[i].file_size;
            entry->is_directory = (dirents[i].attr & FAT32_ATTR_DIRECTORY) ? 1 : 0;
            entry->is_hidden = (dirents[i].attr & FAT32_ATTR_HIDDEN) ? 1 : 0;

            dir->position = slot + 1;
            return 0;
        }

        /* Move to next cluster */
        current_cluster = fat32_next_cluster(&fat32_fs, current_cluster);
        if (current_cluster >= 0x0FFFFFF8) return -1;
        slot = (slot / entries_per_cluster + 1) * entries_per_cluster;
    }
}

void vfs_closedir(int fd) {
    vfs_close(fd);
}

int vfs_unlink(const char *path) {
    if (!vfs_initialized) return -1;
    
    char parent_path[VFS_MAX_PATH_LEN];
    char filename[32];
    
    get_parent_path(path, parent_path);
    get_filename(path, filename);
    
    u32 parent_cluster;
    int is_dir;
    if (resolve_path(parent_path, &parent_cluster, &is_dir) != 0) {
        return -1;
    }
    
    if (fat32_delete_entry(&fat32_fs, parent_cluster, filename) != FAT32_OK) {
        return -1;
    }
    
    return 0;
}

int vfs_exists(const char *path) {
    u32 cluster;
    int is_dir;
    return resolve_path(path, &cluster, &is_dir) == 0;
}

int vfs_is_dir(const char *path) {
    u32 cluster;
    int is_dir;
    if (resolve_path(path, &cluster, &is_dir) != 0) {
        return 0;
    }
    return is_dir;
}

int vfs_stat(const char *path, vfs_dirent_t *stat) {
    if (!vfs_initialized || !stat) return -1;
    
    char parent_path[VFS_MAX_PATH_LEN];
    char filename[32];
    
    get_parent_path(path, parent_path);
    get_filename(path, filename);
    
    u32 parent_cluster;
    int is_dir;
    if (resolve_path(parent_path, &parent_cluster, &is_dir) != 0 || !is_dir) {
        return -1;
    }
    
    fat32_dirent_t entry;
    if (fat32_find_entry(&fat32_fs, parent_cluster, filename, &entry, NULL) != FAT32_OK) {
        return -1;
    }
    
    fat32_83_to_name(entry.name, stat->name);
    stat->size = entry.file_size;
    stat->is_directory = (entry.attr & FAT32_ATTR_DIRECTORY) ? 1 : 0;
    stat->is_hidden = (entry.attr & FAT32_ATTR_HIDDEN) ? 1 : 0;
    
    return 0;
}
