/*
 * editor.c - Simple text editor application
 *
 * A basic text editor with a menu bar (File > Save, Exit),
 * multiline text input, and file I/O via VFS.
 */

#include "editor.h"
#include "winsrv.h"
#include "window.h"
#include "framebuffer.h"
#include "font.h"
#include "string.h"
#include "vfs.h"

/* Layout */
#define ED_COLS         80
#define ED_VISIBLE_ROWS 22
#define MENUBAR_H       20
#define TEXT_PAD         4

#define ED_TEXT_W  (ED_COLS * FONT_WIDTH + 2 * TEXT_PAD)
#define ED_TEXT_H  (ED_VISIBLE_ROWS * FONT_HEIGHT + MENUBAR_H + TEXT_PAD)

/* Text buffer */
#define ED_BUF_SIZE  16384
static char ed_buf[ED_BUF_SIZE];
static int ed_len;          /* number of chars in buffer */
static int ed_cursor;       /* cursor position (index into buffer) */
static int ed_scroll_y;     /* first visible line */

/* File path */
static char ed_path[VFS_MAX_PATH_LEN];

/* Menu state */
static int menu_open;

/* Window */
static win_handle_t ed_handle = WIN_HANDLE_INVALID;
static window_t *ed_win = NULL;

/* Colors */
#define COL_BG          fb_rgb(0x1E, 0x1E, 0x2E)
#define COL_TEXT        fb_rgb(0xCD, 0xD6, 0xF4)
#define COL_CURSOR_BG   fb_rgb(0xF5, 0xE0, 0xDC)
#define COL_CURSOR_FG   fb_rgb(0x1E, 0x1E, 0x2E)
#define COL_MENU_BG     fb_rgb(0x31, 0x32, 0x44)
#define COL_MENU_TEXT   fb_rgb(0xCD, 0xD6, 0xF4)
#define COL_MENU_HL     fb_rgb(0x45, 0x47, 0x5A)
#define COL_DROP_BG     fb_rgb(0x31, 0x32, 0x44)
#define COL_DROP_BORDER fb_rgb(0x58, 0x5B, 0x70)
#define COL_LINENUM_FG  fb_rgb(0x58, 0x5B, 0x70)
#define COL_STATUS_BG   fb_rgb(0x31, 0x32, 0x44)
#define COL_STATUS_FG   fb_rgb(0xA6, 0xAD, 0xC8)

/* ---- helpers ---- */

/* Count the line number the cursor is on (0-based) */
static int cursor_line(void) {
    int line = 0;
    for (int i = 0; i < ed_cursor; i++)
        if (ed_buf[i] == '\n') line++;
    return line;
}

/* Get column of cursor within its line */
static int cursor_col(void) {
    int col = 0;
    for (int i = ed_cursor - 1; i >= 0; i--) {
        if (ed_buf[i] == '\n') break;
        col++;
    }
    return col;
}

/* Ensure the cursor line is visible */
static void ensure_visible(void) {
    int cl = cursor_line();
    if (cl < ed_scroll_y)
        ed_scroll_y = cl;
    if (cl >= ed_scroll_y + ED_VISIBLE_ROWS)
        ed_scroll_y = cl - ED_VISIBLE_ROWS + 1;
}

/* ---- drawing helpers ---- */

static void fill_rect(u32 *buf, u32 pitch, int x0, int y0, int w, int h, u32 color) {
    for (int y = y0; y < y0 + h; y++) {
        u32 *row = (u32 *)((u8 *)buf + y * pitch);
        for (int x = x0; x < x0 + w; x++)
            row[x] = color;
    }
}

/* ---- file I/O ---- */

static void ed_load_file(void) {
    ed_len = 0;
    ed_cursor = 0;
    ed_scroll_y = 0;

    int fd = vfs_open(ed_path, VFS_O_RDONLY);
    if (fd < 0) return; /* file doesn't exist yet — start empty */

    int n;
    while (ed_len < ED_BUF_SIZE - 1) {
        n = vfs_read(fd, ed_buf + ed_len, (u32)(ED_BUF_SIZE - 1 - ed_len));
        if (n <= 0) break;
        ed_len += n;
    }
    ed_buf[ed_len] = '\0';
    vfs_close(fd);
}

static void ed_save_file(void) {
    int fd = vfs_open(ed_path, VFS_O_WRONLY | VFS_O_CREAT | VFS_O_TRUNC);
    if (fd < 0) return;

    int written = 0;
    while (written < ed_len) {
        int n = vfs_write(fd, ed_buf + written, (u32)(ed_len - written));
        if (n <= 0) break;
        written += n;
    }
    vfs_close(fd);
}

/* ---- insert / delete ---- */

static void ed_insert_char(char c) {
    if (ed_len >= ED_BUF_SIZE - 1) return;

    /* Shift right from cursor */
    for (int i = ed_len; i > ed_cursor; i--)
        ed_buf[i] = ed_buf[i - 1];

    ed_buf[ed_cursor] = c;
    ed_len++;
    ed_cursor++;
    ed_buf[ed_len] = '\0';
    ensure_visible();
}

static void ed_backspace(void) {
    if (ed_cursor <= 0) return;

    /* Shift left over the deleted char */
    for (int i = ed_cursor - 1; i < ed_len - 1; i++)
        ed_buf[i] = ed_buf[i + 1];

    ed_len--;
    ed_cursor--;
    ed_buf[ed_len] = '\0';
    ensure_visible();
}

/* ---- close editor ---- */

static void ed_close(void) {
    if (ed_handle != WIN_HANDLE_INVALID) {
        winsrv_destroy(ed_handle, 0);
        ed_handle = WIN_HANDLE_INVALID;
        ed_win = NULL;
        menu_open = 0;
    }
}

/* ---- paint ---- */

static void ed_on_paint(window_t *win) {
    u32 *buf = win->backbuffer;
    u32 pitch = win->buf_pitch;
    int cw = win->content_w;
    int ch = win->content_h;

    /* Background */
    fill_rect(buf, pitch, 0, 0, cw, ch, COL_BG);

    /* Menu bar */
    fill_rect(buf, pitch, 0, 0, cw, MENUBAR_H, COL_MENU_BG);
    font_draw_string(buf, pitch, 8, (MENUBAR_H - FONT_HEIGHT) / 2,
                     "File", COL_MENU_TEXT, COL_MENU_BG);

    /* Text area */
    int text_y0 = MENUBAR_H;
    int cur_line = cursor_line();
    int cur_col_val = cursor_col();

    /* Find start of line ed_scroll_y in buffer */
    int line = 0;
    int buf_offset = 0;
    while (line < ed_scroll_y && buf_offset < ed_len) {
        if (ed_buf[buf_offset] == '\n') line++;
        buf_offset++;
    }

    /* Draw visible lines */
    for (int row = 0; row < ED_VISIBLE_ROWS; row++) {
        int py = text_y0 + row * FONT_HEIGHT;
        int screen_line = ed_scroll_y + row;

        if (py + FONT_HEIGHT > ch) break;

        /* Draw characters on this line */
        int col = 0;
        while (buf_offset < ed_len && ed_buf[buf_offset] != '\n') {
            int px = TEXT_PAD + col * FONT_WIDTH;
            if (px + FONT_WIDTH > cw) break;

            u32 fg = COL_TEXT;
            u32 bg = COL_BG;

            /* Cursor highlight */
            if (screen_line == cur_line && col == cur_col_val) {
                fg = COL_CURSOR_FG;
                bg = COL_CURSOR_BG;
            }

            font_draw_char(buf, pitch, px, py, ed_buf[buf_offset], fg, bg);
            col++;
            buf_offset++;
        }

        /* Draw cursor at end of line if cursor is here */
        if (screen_line == cur_line && col == cur_col_val) {
            int px = TEXT_PAD + col * FONT_WIDTH;
            if (px + FONT_WIDTH <= cw) {
                fill_rect(buf, pitch, px, py, FONT_WIDTH, FONT_HEIGHT, COL_CURSOR_BG);
            }
        }

        /* Skip the newline */
        if (buf_offset < ed_len && ed_buf[buf_offset] == '\n')
            buf_offset++;
    }

    /* Dropdown menu */
    if (menu_open) {
        int mx = 4;
        int my = MENUBAR_H;
        int mw = 80;
        int mh = 2 * FONT_HEIGHT + 8;

        /* Border */
        fill_rect(buf, pitch, mx, my, mw, mh, COL_DROP_BORDER);
        fill_rect(buf, pitch, mx + 1, my + 1, mw - 2, mh - 2, COL_DROP_BG);

        /* Items */
        font_draw_string(buf, pitch, mx + 8, my + 4,
                         "Save", COL_MENU_TEXT, COL_DROP_BG);
        font_draw_string(buf, pitch, mx + 8, my + 4 + FONT_HEIGHT,
                         "Exit", COL_MENU_TEXT, COL_DROP_BG);
    }
}

/* ---- mouse ---- */

static void ed_on_mouse(window_t *win, int x, int y, u8 buttons) {
    (void)win;
    if (!(buttons & 0x01)) return;

    if (menu_open) {
        int mx = 4;
        int my = MENUBAR_H;
        int mw = 80;

        /* Check if click is inside dropdown */
        if (x >= mx && x < mx + mw && y >= my) {
            int item = (y - my - 4) / FONT_HEIGHT;
            if (item == 0) {
                ed_save_file();
                menu_open = 0;
            } else if (item == 1) {
                menu_open = 0;
                ed_close();
                return;
            }
        }
        menu_open = 0;
        return;
    }

    /* Click on menu bar "File" area */
    if (y < MENUBAR_H && x < 48) {
        menu_open = 1;
        return;
    }

    /* Click in text area — place cursor */
    if (y >= MENUBAR_H) {
        int clicked_row = (y - MENUBAR_H) / FONT_HEIGHT;
        int clicked_col = (x - TEXT_PAD) / FONT_WIDTH;
        if (clicked_col < 0) clicked_col = 0;

        int target_line = ed_scroll_y + clicked_row;

        /* Find start of target_line in buffer */
        int line = 0;
        int pos = 0;
        while (line < target_line && pos < ed_len) {
            if (ed_buf[pos] == '\n') line++;
            pos++;
        }

        /* Now pos is at start of target_line (or end of buffer) */
        if (line == target_line) {
            /* Advance to clicked_col */
            int col = 0;
            while (col < clicked_col && pos < ed_len && ed_buf[pos] != '\n') {
                col++;
                pos++;
            }
            ed_cursor = pos;
        }
    }
}

/* ---- keyboard ---- */

static void ed_on_key(window_t *win, char key, u8 modifiers) {
    (void)win;

    /* Close menu on any key */
    if (menu_open) {
        menu_open = 0;
        return;
    }

    /* Ctrl+S = save (0x13) */
    if ((modifiers & 0x02) && (key == 0x13)) {
        ed_save_file();
        return;
    }

    /* Ctrl+Q = quit (0x11) */
    if ((modifiers & 0x02) && (key == 0x11)) {
        ed_close();
        return;
    }

    if (key == '\b') {
        ed_backspace();
        return;
    }

    if (key == '\n') {
        ed_insert_char('\n');
        return;
    }

    if (key == '\t') {
        /* Insert 4 spaces */
        for (int i = 0; i < 4; i++)
            ed_insert_char(' ');
        return;
    }

    /* Printable ASCII */
    if (key >= 0x20 && key <= 0x7E) {
        ed_insert_char(key);
    }
}

/* ---- public API ---- */

void editor_open(const char *path) {
    /* If already open, just focus */
    if (ed_handle != WIN_HANDLE_INVALID) {
        winsrv_focus(ed_handle);
        return;
    }

    /* Store path */
    strncpy(ed_path, path, VFS_MAX_PATH_LEN - 1);
    ed_path[VFS_MAX_PATH_LEN - 1] = '\0';

    /* Reset state */
    menu_open = 0;
    ed_len = 0;
    ed_cursor = 0;
    ed_scroll_y = 0;
    ed_buf[0] = '\0';

    /* Load file contents */
    ed_load_file();

    /* Build title: "Edit - filename" */
    char title[WM_TITLE_MAX_LEN];
    /* Find last '/' for filename */
    const char *fname = path;
    for (const char *p = path; *p; p++)
        if (*p == '/') fname = p + 1;

    strcpy(title, "Edit - ");
    /* Append filename (truncated to fit) */
    int tlen = (int)strlen(title);
    int flen = (int)strlen(fname);
    int max_copy = WM_TITLE_MAX_LEN - tlen - 1;
    if (flen > max_copy) flen = max_copy;
    for (int i = 0; i < flen; i++)
        title[tlen + i] = fname[i];
    title[tlen + flen] = '\0';

    int win_w = ED_TEXT_W + 2 * WM_BORDER_WIDTH;
    int win_h = ED_TEXT_H + WM_TITLE_HEIGHT + WM_BORDER_WIDTH;

    ed_handle = winsrv_create(0, title, 100, 50, win_w, win_h);
    if (ed_handle == WIN_HANDLE_INVALID) return;

    ed_win = winsrv_get_window(ed_handle);
    if (ed_win) {
        ed_win->on_paint = ed_on_paint;
        ed_win->on_mouse = ed_on_mouse;
        ed_win->on_key = ed_on_key;
    }
}
