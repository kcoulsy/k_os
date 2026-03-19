/*
 * syscall.h - System Call interface
 *
 * System calls allow user-mode programs to request services from the kernel.
 * We use the classic int 0x80 convention.
 *
 * Syscall convention:
 *   EAX = syscall number
 *   EBX = argument 1
 *   ECX = argument 2
 *   EDX = argument 3
 *   Return value in EAX
 */

#ifndef SYSCALL_H
#define SYSCALL_H

#include "types.h"

/* Syscall numbers */
#define SYS_EXIT        0   /* exit(status) - terminate process */
#define SYS_WRITE       1   /* write(fd, buf, count) - write to console */
#define SYS_GETPID      2   /* getpid() - get process ID */
#define SYS_YIELD       3   /* yield() - give up CPU */
#define SYS_GETTICKS    4   /* getticks() - get timer ticks */

/* GUI syscalls */
#define SYS_WIN_CREATE      10  /* win_create(params_ptr) -> handle */
#define SYS_WIN_DESTROY     11  /* win_destroy(handle) -> 0 or -1 */
#define SYS_WIN_GET_BUFFER  12  /* win_get_buffer(handle) -> backbuffer ptr */
#define SYS_WIN_GET_PITCH   13  /* win_get_pitch(handle) -> pitch */
#define SYS_WIN_COMMIT      14  /* win_commit(handle) -> 0 */
#define SYS_WIN_POLL_EVENT  15  /* win_poll_event(event_ptr) -> 1 or 0 */
#define SYS_WIN_SET_TITLE   16  /* win_set_title(handle, title_ptr) */
#define SYS_WIN_FOCUS       17  /* win_focus(handle) */
#define SYS_WIN_LIST        18  /* win_list(info_ptr, max_count) -> count */
#define SYS_SPAWN           19  /* spawn(name_ptr, entry_ptr) -> pid */

/* Maximum syscall number */
#define MAX_SYSCALLS    20

/* Parameters struct for SYS_WIN_CREATE (passed by pointer in EBX) */
typedef struct {
    const char *title;
    int x, y, w, h;
} win_create_params_t;

/* Initialize syscall handler */
void syscall_init(void);

/* Syscall handler - called from assembly stub */
void syscall_handler(u32 eax, u32 ebx, u32 ecx, u32 edx);

/* Individual syscall implementations */
u32 sys_exit(u32 status);
u32 sys_write(u32 fd, const char *buf, u32 count);
u32 sys_getpid(void);
u32 sys_yield(void);
u32 sys_getticks(void);

/* Helper functions for user-kernel data transfer */
int copy_from_user(void *kernel_dest, const void *user_src, u32 size);
int copy_to_user(void *user_dest, const void *kernel_src, u32 size);

/* Check if address is in user space */
int is_user_address(u32 addr);

#endif
