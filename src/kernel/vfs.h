/*
 * vfs.h - Virtual File System layer
 *
 * Provides a unified interface for file operations.
 * Currently supports single FAT32 root mount.
 */

#ifndef VFS_H
#define VFS_H

#include "types.h"

#define VFS_MAX_OPEN_FILES  64
#define VFS_MAX_PATH_LEN    256

/* File open flags */
#define VFS_O_RDONLY    0x00
#define VFS_O_WRONLY    0x01
#define VFS_O_RDWR      0x02
#define VFS_O_CREAT     0x04
#define VFS_O_TRUNC     0x08
#define VFS_O_APPEND    0x10

/* Seek whence values */
#define VFS_SEEK_SET    0
#define VFS_SEEK_CUR    1
#define VFS_SEEK_END    2

/* File descriptor structure */
typedef struct {
    int used;               /* Is this fd in use? */
    u32 cluster;            /* Starting cluster */
    u32 position;           /* Current file position */
    u32 size;               /* File size */
    u32 dir_cluster;        /* Parent directory cluster */
    u32 dir_entry_offset;   /* Offset of entry in directory */
    char path[VFS_MAX_PATH_LEN];  /* Full path for re-open */
    int flags;              /* Open flags */
} vfs_fd_t;

/* Directory entry */
typedef struct {
    char name[32];
    u32 size;
    u8 is_directory;
    u8 is_hidden;
} vfs_dirent_t;

/* Initialize VFS and mount root filesystem */
int vfs_init(void);

/* File operations */
int vfs_open(const char *path, int flags);
void vfs_close(int fd);
int vfs_read(int fd, void *buffer, u32 size);
int vfs_write(int fd, void *buffer, u32 size);
s32 vfs_seek(int fd, s32 offset, int whence);
s32 vfs_tell(int fd);

/* Directory operations */
int vfs_mkdir(const char *path);
int vfs_rmdir(const char *path);
int vfs_opendir(const char *path);
int vfs_readdir(int fd, vfs_dirent_t *entry);
void vfs_closedir(int fd);

/* File management */
int vfs_unlink(const char *path);
int vfs_rename(const char *oldpath, const char *newpath);
int vfs_stat(const char *path, vfs_dirent_t *stat);

/* Utility */
int vfs_exists(const char *path);
int vfs_is_dir(const char *path);

#endif
