/*
 * syscall.c - System Call implementation
 *
 * Handles system calls from user-mode processes.
 * Each syscall validates arguments and performs the requested operation.
 */

#include "syscall.h"
#include "process.h"
#include "scheduler.h"
#include "timer.h"
#include "console.h"
#include "winsrv.h"

#define VGA_WHITE   0xF
#define VGA_GREEN   0xA
#define VGA_YELLOW  0xE
#define VGA_CYAN    0xB

/* User space address range */
#define USER_SPACE_START    0x00001000  /* Start above null page */
#define USER_SPACE_END      0xBFFFFFFF  /* End of user space (3GB) */

/* Check if address is valid user space */
int is_user_address(u32 addr) {
    return (addr >= USER_SPACE_START && addr < USER_SPACE_END);
}

/* Copy data from user space to kernel space */
int copy_from_user(void *kernel_dest, const void *user_src, u32 size) {
    u32 src = (u32)user_src;
    u32 dest = (u32)kernel_dest;

    /* Validate user source address */
    if (!is_user_address(src) || !is_user_address(src + size - 1)) {
        return -1;  /* Invalid address */
    }

    /* Copy byte by byte */
    for (u32 i = 0; i < size; i++) {
        ((u8 *)dest)[i] = ((const u8 *)src)[i];
    }

    return 0;
}

/* Copy data from kernel space to user space */
int copy_to_user(void *user_dest, const void *kernel_src, u32 size) {
    u32 dest = (u32)user_dest;
    u32 src = (u32)kernel_src;

    /* Validate user destination address */
    if (!is_user_address(dest) || !is_user_address(dest + size - 1)) {
        return -1;  /* Invalid address */
    }

    /* Copy byte by byte */
    for (u32 i = 0; i < size; i++) {
        ((u8 *)dest)[i] = ((const u8 *)src)[i];
    }

    return 0;
}

/* Syscall: exit - terminate the current process */
u32 sys_exit(u32 status) {
    console_print("[SYSCALL] exit(", VGA_CYAN);
    console_print_dec(status, VGA_YELLOW);
    console_print(") from PID ", VGA_CYAN);
    console_print_dec(current_process ? current_process->pid : 0, VGA_YELLOW);
    console_print("\n", VGA_WHITE);

    if (current_process) {
        /* Clean up all windows owned by this process */
        winsrv_cleanup_pid(current_process->pid);
        process_destroy(current_process);
        current_process = NULL;
    }

    /* Yield to next process - we won't return */
    scheduler_yield();

    /* Should never reach here */
    while (1) {
        __asm__ volatile("hlt");
    }

    return 0;
}

/* Syscall: write - write to console (fd 0 = stdout) */
u32 sys_write(u32 fd, const char *buf, u32 count) {
    /* Only support stdout (fd=0) for now */
    if (fd != 0) {
        return (u32)-1;
    }

    /* Validate buffer */
    if (!buf || !is_user_address((u32)buf)) {
        return (u32)-1;
    }

    /* Limit output size */
    if (count > 1024) {
        count = 1024;
    }

    /* Print character by character from user buffer */
    for (u32 i = 0; i < count; i++) {
        char c;
        if (copy_from_user(&c, buf + i, 1) != 0) {
            return i;  /* Return bytes written so far */
        }

        /* Print single character */
        char str[2] = {c, '\0'};
        console_print(str, VGA_WHITE);

        if (c == '\0') {
            break;
        }
    }

    return count;
}

/* Syscall: getpid - get current process ID */
u32 sys_getpid(void) {
    if (current_process) {
        return current_process->pid;
    }
    return 0;
}

/* Syscall: yield - give up CPU */
u32 sys_yield(void) {
    scheduler_yield();
    return 0;
}

/* Syscall: getticks - get timer ticks */
u32 sys_getticks(void) {
    extern u32 timer_get_ticks(void);
    return timer_get_ticks();
}

/*
 * GUI Syscalls
 *
 * Since all processes currently share the kernel address space,
 * these are essentially validated function calls into winsrv.
 * The PID is always taken from current_process (can't be spoofed).
 */

/* Syscall: win_create - create a window */
static u32 sys_win_create(u32 params_ptr) {
    win_create_params_t *p = (win_create_params_t *)params_ptr;
    u32 pid = current_process ? current_process->pid : 0;
    return (u32)winsrv_create(pid, p->title, p->x, p->y, p->w, p->h);
}

/* Syscall: win_destroy - destroy a window */
static u32 sys_win_destroy(u32 handle) {
    u32 pid = current_process ? current_process->pid : 0;
    return (u32)winsrv_destroy((win_handle_t)handle, pid);
}

/* Syscall: win_get_buffer - get backbuffer pointer */
static u32 sys_win_get_buffer(u32 handle) {
    u32 pid = current_process ? current_process->pid : 0;
    return (u32)winsrv_get_buffer((win_handle_t)handle, pid);
}

/* Syscall: win_get_pitch - get backbuffer pitch */
static u32 sys_win_get_pitch(u32 handle) {
    u32 pid = current_process ? current_process->pid : 0;
    return winsrv_get_pitch((win_handle_t)handle, pid);
}

/* Syscall: win_commit - mark window dirty */
static u32 sys_win_commit(u32 handle) {
    u32 pid = current_process ? current_process->pid : 0;
    winsrv_commit((win_handle_t)handle, pid);
    return 0;
}

/* Syscall: win_poll_event - non-blocking event poll */
static u32 sys_win_poll_event(u32 event_ptr) {
    u32 pid = current_process ? current_process->pid : 0;
    gui_event_t *evt = (gui_event_t *)event_ptr;
    return (u32)winsrv_poll_event(pid, evt);
}

/* Syscall: win_set_title - change window title */
static u32 sys_win_set_title(u32 handle, u32 title_ptr) {
    u32 pid = current_process ? current_process->pid : 0;
    winsrv_set_title((win_handle_t)handle, pid, (const char *)title_ptr);
    return 0;
}

/* Syscall: win_focus - request focus */
static u32 sys_win_focus(u32 handle) {
    winsrv_focus((win_handle_t)handle);
    return 0;
}

/* Syscall: win_list - list all windows */
static u32 sys_win_list(u32 info_ptr, u32 max_count) {
    win_info_t *out = (win_info_t *)info_ptr;
    return (u32)winsrv_list(out, (int)max_count);
}

/* Syscall: spawn - create a new process */
static u32 sys_spawn(u32 name_ptr, u32 entry_ptr) {
    const char *name = (const char *)name_ptr;
    void (*entry)(void) = (void (*)(void))entry_ptr;
    process_t *proc = process_create(name, entry);
    if (!proc) return (u32)-1;
    return proc->pid;
}

/* Syscall dispatch table */
typedef u32 (*syscall_fn_t)(u32, u32, u32);

static syscall_fn_t syscall_table[MAX_SYSCALLS] = {
    [SYS_EXIT]          = (syscall_fn_t)sys_exit,
    [SYS_WRITE]         = (syscall_fn_t)sys_write,
    [SYS_GETPID]        = (syscall_fn_t)sys_getpid,
    [SYS_YIELD]         = (syscall_fn_t)sys_yield,
    [SYS_GETTICKS]      = (syscall_fn_t)sys_getticks,
    [SYS_WIN_CREATE]    = (syscall_fn_t)sys_win_create,
    [SYS_WIN_DESTROY]   = (syscall_fn_t)sys_win_destroy,
    [SYS_WIN_GET_BUFFER]= (syscall_fn_t)sys_win_get_buffer,
    [SYS_WIN_GET_PITCH] = (syscall_fn_t)sys_win_get_pitch,
    [SYS_WIN_COMMIT]    = (syscall_fn_t)sys_win_commit,
    [SYS_WIN_POLL_EVENT]= (syscall_fn_t)sys_win_poll_event,
    [SYS_WIN_SET_TITLE] = (syscall_fn_t)sys_win_set_title,
    [SYS_WIN_FOCUS]     = (syscall_fn_t)sys_win_focus,
    [SYS_WIN_LIST]      = (syscall_fn_t)sys_win_list,
    [SYS_SPAWN]         = (syscall_fn_t)sys_spawn,
};

/* Main syscall handler - called from assembly */
void syscall_handler(u32 eax, u32 ebx, u32 ecx, u32 edx) {
    u32 syscall_num = eax;

    /* Validate syscall number */
    if (syscall_num >= MAX_SYSCALLS) {
        console_print("[SYSCALL] Invalid syscall: ", 0x0C);
        console_print_dec(syscall_num, 0x0C);
        console_print("\n", VGA_WHITE);
        return;
    }

    /* Dispatch to syscall handler */
    syscall_fn_t fn = syscall_table[syscall_num];
    if (fn) {
        u32 ret = fn(ebx, ecx, edx);
        /* Return value should be placed in EAX by caller */
        (void)ret;
    }
}

/* Initialize syscall subsystem */
void syscall_init(void) {
    console_print("Syscalls: initialized (", VGA_WHITE);
    console_print_dec(MAX_SYSCALLS, VGA_YELLOW);
    console_print(" syscalls)\n", VGA_WHITE);
}
