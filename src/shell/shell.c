/*
 * shell.c - Kernel shell
 *
 * Command loop: print prompt, read line, parse, dispatch.
 * Built-in commands are stored in a function pointer table.
 */

#include "shell.h"
#include "console.h"
#include "vga_text.h"
#include "vfs.h"
#include "string.h"

#define MAX_CMD_LEN   256
#define MAX_ARGS      16

/* Forward declarations of built-in command handlers */
static void cmd_help(int argc, char **argv);
static void cmd_echo(int argc, char **argv);
static void cmd_clear(int argc, char **argv);
static void cmd_ls(int argc, char **argv);
static void cmd_cat(int argc, char **argv);

typedef struct {
    const char *name;
    const char *description;
    void (*handler)(int argc, char **argv);
} shell_command_t;

static const shell_command_t commands[] = {
    { "help",  "List available commands",    cmd_help  },
    { "echo",  "Print arguments to console", cmd_echo  },
    { "clear", "Clear the screen",           cmd_clear },
    { "ls",    "List directory contents",     cmd_ls    },
    { "cat",   "Print file contents",         cmd_cat   },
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
    const char *path = (argc > 1) ? argv[1] : "/";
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

    int fd = vfs_open(argv[1], VFS_O_RDONLY);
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

/* --- Shell public API --- */

void shell_init(void) {
    /* Nothing to initialize yet */
}

void shell_run(void) {
    u8 prompt_col = VGA_COLOR(VGA_LTGREEN, VGA_BLACK);
    u8 err_col = VGA_COLOR(VGA_LTRED, VGA_BLACK);

    while (1) {
        console_print("k_os> ", prompt_col);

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
