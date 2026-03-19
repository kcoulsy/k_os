/*
 * shell.c - Kernel shell
 *
 * Command loop: print prompt, read line, parse, dispatch.
 * Built-in commands are stored in a function pointer table.
 */

#include "shell.h"
#include "display.h"
#include "vga_text.h"
#include "vfs.h"
#include "string.h"
#include "port.h"
#include "calculator.h"
#include "editor.h"

#define MAX_CMD_LEN   256
#define MAX_ARGS      16

/* Current working directory */
static char cwd[VFS_MAX_PATH_LEN] = "/";

/* Resolve a (possibly relative) path against cwd into an absolute path.
 * Returns 0 on success, -1 if the result would overflow. */
static int shell_resolve_path(const char *input, char *output) {
    char tmp[VFS_MAX_PATH_LEN];

    if (input[0] == '/') {
        /* Absolute path — use as-is */
        if (strlen(input) >= VFS_MAX_PATH_LEN) return -1;
        strcpy(tmp, input);
    } else {
        /* Relative — prepend cwd */
        if (strlen(cwd) + 1 + strlen(input) >= VFS_MAX_PATH_LEN) return -1;
        strcpy(tmp, cwd);
        if (!(cwd[0] == '/' && cwd[1] == '\0'))
            strcat(tmp, "/");
        strcat(tmp, input);
    }

    /* Normalize: split by '/', handle "." and ".." */
    /* We store component pointers for reconstruction */
    char *components[64];
    int depth = 0;

    char *p = tmp;
    if (*p == '/') p++;  /* skip leading slash */

    while (*p) {
        /* skip consecutive slashes */
        while (*p == '/') p++;
        if (*p == '\0') break;

        char *start = p;
        while (*p && *p != '/') p++;
        if (*p) { *p = '\0'; p++; }

        if (strcmp(start, ".") == 0) {
            continue;
        } else if (strcmp(start, "..") == 0) {
            if (depth > 0) depth--;
        } else {
            components[depth++] = start;
        }
    }

    /* Rebuild absolute path */
    output[0] = '\0';
    for (int i = 0; i < depth; i++) {
        u32 cur_len = strlen(output);
        if (cur_len + 1 + strlen(components[i]) >= VFS_MAX_PATH_LEN)
            return -1;
        output[cur_len] = '/';
        output[cur_len + 1] = '\0';
        strcat(output, components[i]);
    }
    if (depth == 0) {
        output[0] = '/';
        output[1] = '\0';
    }

    return 0;
}

/* Forward declarations of built-in command handlers */
static void cmd_help(int argc, char **argv);
static void cmd_echo(int argc, char **argv);
static void cmd_clear(int argc, char **argv);
static void cmd_ls(int argc, char **argv);
static void cmd_cat(int argc, char **argv);
static void cmd_uname(int argc, char **argv);
static void cmd_reboot(int argc, char **argv);
static void cmd_shutdown(int argc, char **argv);
static void cmd_cd(int argc, char **argv);
static void cmd_pwd(int argc, char **argv);
static void cmd_touch(int argc, char **argv);
static void cmd_mkdir(int argc, char **argv);
static void cmd_rm(int argc, char **argv);
static void cmd_calc(int argc, char **argv);
static void cmd_edit(int argc, char **argv);

typedef struct {
    const char *name;
    const char *description;
    void (*handler)(int argc, char **argv);
} shell_command_t;

static const shell_command_t commands[] = {
    { "help",     "List available commands",    cmd_help     },
    { "echo",     "Print arguments to console", cmd_echo     },
    { "clear",    "Clear the screen",           cmd_clear    },
    { "ls",       "List directory contents",     cmd_ls       },
    { "cat",      "Print file contents",         cmd_cat      },
    { "cd",       "Change directory",            cmd_cd       },
    { "pwd",      "Print working directory",     cmd_pwd      },
    { "touch",    "Create an empty file",        cmd_touch    },
    { "mkdir",    "Create a directory",          cmd_mkdir    },
    { "rm",       "Remove file or directory",    cmd_rm       },
    { "uname",    "Print system information",    cmd_uname    },
    { "reboot",   "Reboot the system",           cmd_reboot   },
    { "shutdown", "Shut down the system",        cmd_shutdown },
    { "calc",     "Open calculator",             cmd_calc     },
    { "edit",     "Open text editor",            cmd_edit     },
    { NULL, NULL, NULL }
};

#define NUM_COMMANDS (sizeof(commands) / sizeof(commands[0]) - 1)

static char line_buf[MAX_CMD_LEN];
static char *argv_buf[MAX_ARGS];

/* Tokenize a line into argc/argv */
static int tokenize(char *line, char **argv, int max_args) {
    int argc = 0;
    char *p = line;

    while (*p && argc < max_args) {
        /* Skip whitespace */
        while (*p == ' ' || *p == '\t')
            p++;
        if (*p == '\0')
            break;

        argv[argc++] = p;

        /* Find end of token */
        while (*p && *p != ' ' && *p != '\t')
            p++;
        if (*p) {
            *p = '\0';
            p++;
        }
    }

    return argc;
}

/* --- Built-in command handlers --- */

static void cmd_help(int argc, char **argv) {
    (void)argc;
    (void)argv;
    u8 hdr = VGA_COLOR(VGA_LTCYAN, VGA_BLACK);
    u8 name_col = VGA_COLOR(VGA_LTGREEN, VGA_BLACK);
    u8 desc_col = VGA_COLOR(VGA_LTGRAY, VGA_BLACK);

    console_print("Available commands:\n", hdr);
    for (u32 i = 0; i < NUM_COMMANDS; i++) {
        console_print("  ", desc_col);
        console_print(commands[i].name, name_col);
        /* Pad to column 10 */
        int pad = 10 - (int)strlen(commands[i].name);
        while (pad-- > 0)
            console_putchar(' ', desc_col);
        console_print(commands[i].description, desc_col);
        console_putchar('\n', desc_col);
    }
}

static void cmd_echo(int argc, char **argv) {
    u8 color = VGA_COLOR(VGA_WHITE, VGA_BLACK);
    for (int i = 1; i < argc; i++) {
        if (i > 1)
            console_putchar(' ', color);
        console_print(argv[i], color);
    }
    console_putchar('\n', color);
}

static void cmd_clear(int argc, char **argv) {
    (void)argc;
    (void)argv;
    console_clear();
}

static void cmd_ls(int argc, char **argv) {
    char resolved[VFS_MAX_PATH_LEN];
    const char *path;

    if (argc > 1) {
        if (shell_resolve_path(argv[1], resolved) != 0) {
            console_print("ls: path too long\n",
                          VGA_COLOR(VGA_LTRED, VGA_BLACK));
            return;
        }
        path = resolved;
    } else {
        path = cwd;
    }

    u8 col_ok = VGA_COLOR(VGA_LTGRAY, VGA_BLACK);
    u8 col_dir = VGA_COLOR(VGA_LTCYAN, VGA_BLACK);
    u8 col_err = VGA_COLOR(VGA_LTRED, VGA_BLACK);

    if (!vfs_exists(path)) {
        console_print("ls: cannot access '", col_err);
        console_print(path, col_err);
        console_print("': No such directory\n", col_err);
        return;
    }

    int fd = vfs_opendir(path);
    if (fd < 0) {
        console_print("ls: cannot open '", col_err);
        console_print(path, col_err);
        console_print("'\n", col_err);
        return;
    }

    vfs_dirent_t entry;
    int found = 0;
    while (vfs_readdir(fd, &entry) == 0) {
        found = 1;
        if (entry.is_directory) {
            console_print(entry.name, col_dir);
            console_print("/", col_dir);
        } else {
            console_print(entry.name, col_ok);
        }
        console_print("  ", col_ok);
    }

    if (!found) {
        console_print("(empty directory)\n", col_ok);
    } else {
        console_putchar('\n', col_ok);
    }

    vfs_closedir(fd);
}

static void cmd_cat(int argc, char **argv) {
    u8 col_err = VGA_COLOR(VGA_LTRED, VGA_BLACK);
    u8 col_ok = VGA_COLOR(VGA_WHITE, VGA_BLACK);

    if (argc < 2) {
        console_print("Usage: cat <file>\n", col_err);
        return;
    }

    char resolved[VFS_MAX_PATH_LEN];
    if (shell_resolve_path(argv[1], resolved) != 0) {
        console_print("cat: path too long\n", col_err);
        return;
    }

    int fd = vfs_open(resolved, VFS_O_RDONLY);
    if (fd < 0) {
        console_print("cat: cannot open '", col_err);
        console_print(argv[1], col_err);
        console_print("'\n", col_err);
        return;
    }

    char buf[513];
    int n;
    while ((n = vfs_read(fd, buf, 512)) > 0) {
        buf[n] = '\0';
        console_print(buf, col_ok);
    }

    /* Ensure we end on a newline */
    console_putchar('\n', col_ok);
    vfs_close(fd);
}

static void cmd_uname(int argc, char **argv) {
    (void)argc;
    (void)argv;
    console_print("k_os v0.1.0\n", VGA_COLOR(VGA_WHITE, VGA_BLACK));
}

static void cmd_reboot(int argc, char **argv) {
    (void)argc;
    (void)argv;
    console_print("Rebooting...\n", VGA_COLOR(VGA_YELLOW, VGA_BLACK));
    /* Pulse the keyboard controller reset line */
    outb(0x64, 0xFE);
    /* Fallback: halt */
    for (;;)
        __asm__ volatile("hlt");
}

static void cmd_shutdown(int argc, char **argv) {
    (void)argc;
    (void)argv;
    console_print("Shutting down...\n", VGA_COLOR(VGA_YELLOW, VGA_BLACK));
    /* QEMU ACPI shutdown */
    outw(0x604, 0x2000);
    /* Fallback */
    console_print("System halted.\n", VGA_COLOR(VGA_LTGRAY, VGA_BLACK));
    for (;;)
        __asm__ volatile("hlt");
}

static void cmd_calc(int argc, char **argv) {
    (void)argc;
    (void)argv;
    calculator_open();
}

static void cmd_edit(int argc, char **argv) {
    u8 col_err = VGA_COLOR(VGA_LTRED, VGA_BLACK);

    if (argc < 2) {
        console_print("Usage: edit <file>\n", col_err);
        return;
    }

    char resolved[VFS_MAX_PATH_LEN];
    if (shell_resolve_path(argv[1], resolved) != 0) {
        console_print("edit: path too long\n", col_err);
        return;
    }

    editor_open(resolved);
}

static void cmd_pwd(int argc, char **argv) {
    (void)argc;
    (void)argv;
    console_print(cwd, VGA_COLOR(VGA_WHITE, VGA_BLACK));
    console_putchar('\n', VGA_COLOR(VGA_WHITE, VGA_BLACK));
}

static void cmd_cd(int argc, char **argv) {
    u8 col_err = VGA_COLOR(VGA_LTRED, VGA_BLACK);

    if (argc < 2) {
        /* cd with no args goes to root */
        strcpy(cwd, "/");
        return;
    }

    char resolved[VFS_MAX_PATH_LEN];
    if (shell_resolve_path(argv[1], resolved) != 0) {
        console_print("cd: path too long\n", col_err);
        return;
    }

    if (!vfs_exists(resolved) || !vfs_is_dir(resolved)) {
        console_print("cd: no such directory: ", col_err);
        console_print(argv[1], col_err);
        console_putchar('\n', col_err);
        return;
    }

    strcpy(cwd, resolved);
}

static void cmd_touch(int argc, char **argv) {
    u8 col_err = VGA_COLOR(VGA_LTRED, VGA_BLACK);

    if (argc < 2) {
        console_print("Usage: touch <file>\n", col_err);
        return;
    }

    char resolved[VFS_MAX_PATH_LEN];
    if (shell_resolve_path(argv[1], resolved) != 0) {
        console_print("touch: path too long\n", col_err);
        return;
    }

    int fd = vfs_open(resolved, VFS_O_CREAT);
    if (fd < 0) {
        console_print("touch: cannot create '", col_err);
        console_print(argv[1], col_err);
        console_print("'\n", col_err);
        return;
    }
    vfs_close(fd);
}

static void cmd_mkdir(int argc, char **argv) {
    u8 col_err = VGA_COLOR(VGA_LTRED, VGA_BLACK);

    if (argc < 2) {
        console_print("Usage: mkdir <directory>\n", col_err);
        return;
    }

    char resolved[VFS_MAX_PATH_LEN];
    if (shell_resolve_path(argv[1], resolved) != 0) {
        console_print("mkdir: path too long\n", col_err);
        return;
    }

    if (vfs_mkdir(resolved) != 0) {
        console_print("mkdir: cannot create '", col_err);
        console_print(argv[1], col_err);
        console_print("'\n", col_err);
    }
}

static void cmd_rm(int argc, char **argv) {
    u8 col_err = VGA_COLOR(VGA_LTRED, VGA_BLACK);

    if (argc < 2) {
        console_print("Usage: rm [-r] <path>\n", col_err);
        return;
    }

    int recursive = 0;
    const char *target = NULL;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-r") == 0 || strcmp(argv[i], "-rf") == 0) {
            recursive = 1;
        } else {
            target = argv[i];
        }
    }

    if (!target) {
        console_print("Usage: rm [-r] <path>\n", col_err);
        return;
    }

    char resolved[VFS_MAX_PATH_LEN];
    if (shell_resolve_path(target, resolved) != 0) {
        console_print("rm: path too long\n", col_err);
        return;
    }

    /* Refuse to remove root */
    if (strcmp(resolved, "/") == 0) {
        console_print("rm: cannot remove '/'\n", col_err);
        return;
    }

    if (!vfs_exists(resolved)) {
        console_print("rm: no such file: ", col_err);
        console_print(target, col_err);
        console_putchar('\n', col_err);
        return;
    }

    if (vfs_is_dir(resolved)) {
        if (!recursive) {
            console_print("rm: '", col_err);
            console_print(target, col_err);
            console_print("' is a directory (use -r)\n", col_err);
            return;
        }
        if (vfs_rmdir(resolved) != 0) {
            console_print("rm: cannot remove '", col_err);
            console_print(target, col_err);
            console_print("'\n", col_err);
        }
    } else {
        if (vfs_unlink(resolved) != 0) {
            console_print("rm: cannot remove '", col_err);
            console_print(target, col_err);
            console_print("'\n", col_err);
        }
    }
}

/* --- Shell public API --- */

void shell_init(void) {
    /* Nothing to initialize yet */
}

void shell_run(void) {
    u8 prompt_col = VGA_COLOR(VGA_LTGREEN, VGA_BLACK);
    u8 sep_col = VGA_COLOR(VGA_LTGRAY, VGA_BLACK);
    u8 err_col = VGA_COLOR(VGA_LTRED, VGA_BLACK);

    while (1) {
        console_print("k_os:", prompt_col);
        console_print(cwd, sep_col);
        console_print("> ", prompt_col);

        int len = console_readline(line_buf, MAX_CMD_LEN);
        if (len == 0)
            continue;

        int argc = tokenize(line_buf, argv_buf, MAX_ARGS);
        if (argc == 0)
            continue;

        /* Look up command */
        int found = 0;
        for (u32 i = 0; i < NUM_COMMANDS; i++) {
            if (strcmp(argv_buf[0], commands[i].name) == 0) {
                commands[i].handler(argc, argv_buf);
                found = 1;
                break;
            }
        }

        if (!found) {
            console_print(argv_buf[0], err_col);
            console_print(": command not found. Type 'help' for a list.\n", err_col);
        }
    }
}
