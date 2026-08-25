#include "gui.h"
#include "gfx.h"
#include "mouse.h"
#include "keyboard.h"
#include "vga.h"
#include "rtc.h"
#include "cpu.h"
#include "memory.h"
#include "fs.h"
#include "pit.h"
#include "string.h"
#include "ports.h"
#include "proton.h"

#define ICON_N 4
#define WIN_NONE 0
#define WIN_ABOUT 1
#define WIN_FILES 2
#define WIN_SYS 3

typedef struct icon {
    int x, y, w, h;
    const char *label;
    uint8_t id;
} icon_t;

static icon_t icons[ICON_N] = {
    {16, 24, 48, 40, "About", WIN_ABOUT},
    {16, 70, 48, 40, "Files", WIN_FILES},
    {16, 116, 48, 40, "Sys",   WIN_SYS},
    {16, 162, 48, 28, "Exit",  0xFF},
};

static int win;
static int wx, wy, ww, wh;
static int cx, cy;
static int focus;
#define CUR_W 11
#define CUR_H 16
static uint8_t under[CUR_W * CUR_H];
static int cur_saved;
static int cur_sx, cur_sy;
static int dragging;
static int drag_ox, drag_oy;
static int hover;

static void draw_cursor_erase(void) {
    if (!cur_saved) {
        return;
    }
    for (int row = 0; row < CUR_H; row++) {
        for (int col = 0; col < CUR_W; col++) {
            gfx_put(cur_sx + col, cur_sy + row, under[row * CUR_W + col]);
        }
    }
    cur_saved = 0;
}

static void draw_cursor(void) {
    /* fill bits (white) and outline (black) */
    static const uint16_t fill[CUR_H] = {
        0x000, 0x400, 0x600, 0x700, 0x780, 0x7C0, 0x7E0, 0x7F0,
        0x7C0, 0x6C0, 0x460, 0x060, 0x030, 0x030, 0x000, 0x000
    };
    static const uint16_t edge[CUR_H] = {
        0x400, 0x600, 0x700, 0x780, 0x7C0, 0x7E0, 0x7F0, 0x7F8,
        0x7E0, 0x6E0, 0x670, 0x430, 0x058, 0x018, 0x018, 0x000
    };
    draw_cursor_erase();
    cur_sx = cx;
    cur_sy = cy;
    for (int row = 0; row < CUR_H; row++) {
        for (int col = 0; col < CUR_W; col++) {
            uint16_t bit = (uint16_t)(0x400 >> col);
            under[row * CUR_W + col] = gfx_get(cur_sx + col, cur_sy + row);
            if (fill[row] & bit) {
                gfx_put(cur_sx + col, cur_sy + row, C_WHITE);
            } else if (edge[row] & bit) {
                gfx_put(cur_sx + col, cur_sy + row, C_BLACK);
            }
        }
    }
    cur_saved = 1;
}

static void draw_desktop(void) {
    for (int y = 0; y < GFX_H; y++) {
        uint8_t c = (y < 12 || y >= GFX_H - 14) ? C_TITLE :
                    ((y & 7) == 0 ? C_BG2 : C_BG);
        gfx_hline(0, y, GFX_W, c);
    }
    /* faint orbit */
    gfx_rect(120, 40, 170, 120, C_BG2);
    gfx_rect(150, 60, 110, 80, C_PANEL);

    gfx_text(6, 2, "PROTON Desktop", C_ACCENT, 0xFF);
    char clock[24];
    rtc_format(clock, sizeof(clock));
    gfx_text(GFX_W - gfx_text_width(clock) - 4, 2, clock, C_SILVER, 0xFF);

    gfx_text(8, GFX_H - 11, "mouse click/drag  esc quit", C_GRAY, 0xFF);

    for (int i = 0; i < ICON_N; i++) {
        icon_t *ic = &icons[i];
        uint8_t fill = (i == focus) ? C_PANEL2 : ((i == hover) ? C_PANEL : C_ICON);
        gfx_fill(ic->x, ic->y, ic->w, ic->h, C_SHADOW);
        gfx_fill(ic->x - 2, ic->y - 2, ic->w, ic->h, fill);
        gfx_rect(ic->x - 2, ic->y - 2, ic->w, ic->h, C_ACCENT2);
        int tw = gfx_text_width(ic->label);
        gfx_text(ic->x - 2 + (ic->w - tw) / 2, ic->y + ic->h / 2 - 6,
                 ic->label, C_WHITE, 0xFF);
    }
}

static void draw_window_frame(const char *title) {
    gfx_fill(wx + 3, wy + 3, ww, wh, C_SHADOW);
    gfx_fill(wx, wy, ww, wh, C_PANEL);
    gfx_rect(wx, wy, ww, wh, C_ACCENT);
    gfx_fill(wx, wy, ww, 12, C_TITLE);
    gfx_text(wx + 4, wy + 2, title, C_ACCENT, 0xFF);
    gfx_fill(wx + ww - 12, wy + 2, 9, 8, C_HOT);
    gfx_text(wx + ww - 11, wy + 2, "x", C_WHITE, 0xFF);
}

static void draw_about(void) {
    draw_window_frame("About PROTON");
    gfx_text(wx + 8, wy + 20, "PROTON 32-bit System", C_WHITE, 0xFF);
    gfx_text(wx + 8, wy + 32, "v" PROTON_VERSION "  \"" PROTON_CODENAME "\"", C_CYAN, 0xFF);
    gfx_text(wx + 8, wy + 48, "VGA Mode 13h  320x200", C_SILVER, 0xFF);
    gfx_text(wx + 8, wy + 60, "Booted by GNU GRUB", C_SILVER, 0xFF);
    gfx_text(wx + 8, wy + 76, "gui  - this desktop", C_ACCENT, 0xFF);
    gfx_text(wx + 8, wy + 88, "esc - back to text", C_GRAY, 0xFF);
    gfx_text(wx + 8, wy + 108, "ring 0  i386  Multiboot", C_GRAY, 0xFF);
}

static void draw_files(void) {
    draw_window_frame("Ramfs");
    int y = wy + 18;
    gfx_text(wx + 8, y, "name             size", C_ACCENT2, 0xFF);
    y += 10;
    const char *names[] = {"README", "motd", "grub.cfg", "version", 0};
    for (int i = 0; names[i]; i++) {
        fs_file_t *f = fs_find(names[i]);
        if (!f) {
            continue;
        }
        char line[28];
        int n = 0;
        const char *s = f->name;
        while (*s && n < 16) {
            line[n++] = *s++;
        }
        while (n < 17) {
            line[n++] = ' ';
        }
        uint32_t sz = f->size;
        char tmp[8];
        utoa(sz, tmp, 10);
        int t = 0;
        while (tmp[t] && n < 27) {
            line[n++] = tmp[t++];
        }
        line[n] = 0;
        gfx_text(wx + 8, y, line, C_WHITE, 0xFF);
        y += 10;
        if (y > wy + wh - 16) {
            break;
        }
    }
    gfx_text(wx + 8, wy + wh - 14, "readonly system files", C_GRAY, 0xFF);
}

static void draw_sys(void) {
    draw_window_frame("System");
    char vendor[13];
    char line[28];
    cpu_vendor(vendor);
    gfx_text(wx + 8, wy + 20, "cpu", C_ACCENT2, 0xFF);
    gfx_text(wx + 40, wy + 20, vendor, C_WHITE, 0xFF);

    strcpy(line, "mem ");
    char num[12];
    utoa(memory_total_kb(), num, 10);
    strcat(line, num);
    strcat(line, " KiB");
    gfx_text(wx + 8, wy + 34, line, C_WHITE, 0xFF);

    uint32_t ms = pit_uptime_ms();
    strcpy(line, "up  ");
    utoa(ms / 1000, num, 10);
    strcat(line, num);
    strcat(line, " s");
    gfx_text(wx + 8, wy + 48, line, C_WHITE, 0xFF);

    gfx_text(wx + 8, wy + 66, "video  mode 13h", C_SILVER, 0xFF);
    gfx_text(wx + 8, wy + 78, "fb     0xA0000", C_SILVER, 0xFF);
    gfx_text(wx + 8, wy + 90, "loader GNU GRUB", C_SILVER, 0xFF);
    gfx_text(wx + 8, wy + 110, "protected mode ring 0", C_GRAY, 0xFF);
}

static void redraw(void) {
    cur_saved = 0;
    draw_desktop();
    if (win == WIN_ABOUT) {
        draw_about();
    } else if (win == WIN_FILES) {
        draw_files();
    } else if (win == WIN_SYS) {
        draw_sys();
    }
    draw_cursor();
}

static int hit_icon(int x, int y) {
    for (int i = 0; i < ICON_N; i++) {
        icon_t *ic = &icons[i];
        if (x >= ic->x - 2 && x < ic->x + ic->w &&
            y >= ic->y - 2 && y < ic->y + ic->h) {
            return i;
        }
    }
    return -1;
}

static bool hit_close(int x, int y) {
    if (win == WIN_NONE) {
        return false;
    }
    return x >= wx + ww - 12 && x < wx + ww - 2 && y >= wy + 2 && y < wy + 11;
}

static bool hit_title(int x, int y) {
    if (win == WIN_NONE) {
        return false;
    }
    return x >= wx && x < wx + ww - 12 && y >= wy && y < wy + 12;
}

static void clamp_win(void) {
    if (ww < 40) {
        ww = 40;
    }
    if (wh < 20) {
        wh = 20;
    }
    if (wx < 0) {
        wx = 0;
    }
    if (wy < 12) {
        wy = 12;
    }
    if (wx + ww > GFX_W) {
        wx = GFX_W - ww;
    }
    if (wy + wh > GFX_H - 12) {
        wy = GFX_H - 12 - wh;
    }
}

static void place_win(int id) {
    if (id == WIN_ABOUT) {
        wx = 78;
        wy = 28;
        ww = 220;
        wh = 130;
    } else if (id == WIN_FILES) {
        wx = 70;
        wy = 22;
        ww = 230;
        wh = 150;
    } else if (id == WIN_SYS) {
        wx = 74;
        wy = 24;
        ww = 226;
        wh = 144;
    }
    clamp_win();
}

static void open_icon(int i) {
    if (i < 0 || i >= ICON_N) {
        return;
    }
    if (icons[i].id == 0xFF) {
        win = 0xFF; /* exit */
        return;
    }
    win = icons[i].id;
    place_win(win);
}

void gui_run(void) {
    keyboard_flush();
    mouse_init();
    mouse_set(160, 100);
    cx = 160;
    cy = 100;
    win = WIN_NONE;
    focus = 0;
    hover = -1;
    dragging = 0;
    cur_saved = 0;

    gfx_set_mode13();
    redraw();

    uint32_t last_clock = 0;
    bool running = true;

    while (running) {
        mouse_state_t m;
        mouse_poll(&m);
        cx = m.x;
        cy = m.y;

        int dirty = 0;
        if (m.pressed) {
            if (hit_close(cx, cy)) {
                win = WIN_NONE;
                dragging = 0;
                dirty = 1;
            } else if (hit_title(cx, cy)) {
                dragging = 1;
                drag_ox = cx - wx;
                drag_oy = cy - wy;
            } else {
                int hi = hit_icon(cx, cy);
                if (hi >= 0) {
                    focus = hi;
                    open_icon(hi);
                    if (win == 0xFF) {
                        running = false;
                        break;
                    }
                    dirty = 1;
                }
            }
        }
        if (m.released) {
            dragging = 0;
        }
        if (dragging && win != WIN_NONE && (m.moved || m.held)) {
            wx = cx - drag_ox;
            wy = cy - drag_oy;
            clamp_win();
            dirty = 1;
        }
        {
            int hi = dragging ? -1 : hit_icon(cx, cy);
            if (hi != hover) {
                hover = hi;
                dirty = 1;
            }
        }
        if (dirty) {
            redraw();
        } else if (m.moved) {
            draw_cursor();
        }

        int k = keyboard_poll();
        if (k >= 0) {
            int step = keyboard_shift() ? 12 : 4;
            if (k == KEY_ESC || k == 'q' || k == 'Q') {
                if (win != WIN_NONE) {
                    win = WIN_NONE;
                    redraw();
                } else {
                    running = false;
                }
            } else if (k == KEY_LEFT) {
                cx -= step;
                if (cx < 0) cx = 0;
                mouse_set(cx, cy);
                draw_cursor();
            } else if (k == KEY_RIGHT) {
                cx += step;
                if (cx > GFX_W - 1) cx = GFX_W - 1;
                mouse_set(cx, cy);
                draw_cursor();
            } else if (k == KEY_UP) {
                cy -= step;
                if (cy < 0) cy = 0;
                mouse_set(cx, cy);
                draw_cursor();
            } else if (k == KEY_DOWN) {
                cy += step;
                if (cy > GFX_H - 1) cy = GFX_H - 1;
                mouse_set(cx, cy);
                draw_cursor();
            } else if (k == '\t') {
                focus = (focus + 1) % ICON_N;
                cx = icons[focus].x + 16;
                cy = icons[focus].y + 16;
                redraw();
            } else if (k == '\n' || k == ' ') {
                if (win != WIN_NONE && hit_close(cx, cy)) {
                    win = WIN_NONE;
                    redraw();
                } else {
                    int hi = hit_icon(cx, cy);
                    if (hi < 0) {
                        hi = focus;
                    }
                    open_icon(hi);
                    if (win == 0xFF) {
                        running = false;
                    } else {
                        redraw();
                    }
                }
            } else if (k == '1') {
                open_icon(0);
                redraw();
            } else if (k == '2') {
                open_icon(1);
                redraw();
            } else if (k == '3') {
                open_icon(2);
                redraw();
            } else if (k == '4') {
                running = false;
            }
        }

        uint32_t now = pit_uptime_ms();
        if (now - last_clock > 1000) {
            last_clock = now;
            char clock[24];
            rtc_format(clock, sizeof(clock));
            draw_cursor_erase();
            gfx_fill(GFX_W - 164, 0, 164, 12, C_TITLE);
            gfx_text(GFX_W - gfx_text_width(clock) - 4, 2, clock, C_SILVER, 0xFF);
            draw_cursor();
        }

        cpu_halt();
    }

    gfx_set_text();
    vga_init();
    vga_enable_status(true);
    vga_set_color(vga_color(COLOR_LIGHT_CYAN, COLOR_BLACK));
    kprintf("left PROTON desktop (mode 13h -> text 80x25)\n");
}
