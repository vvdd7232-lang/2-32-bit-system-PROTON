/* GNU GRUB 2.12-PROTON — text menu + mini command line. */

#include <stdint.h>
#include <stddef.h>

extern void grub_load_kernel(void);

#define VGA ((volatile uint16_t *)0xB8000)
#define COLS 80
#define ROWS 25

#define C_NORMAL  0x07  /* grey on black  — unused after theme */
#define C_BG      0x17  /* white on blue  */
#define C_BOX     0x1F  /* bright white on blue */
#define C_SEL     0x70  /* black on grey  */
#define C_TITLE   0x1E  /* yellow on blue */
#define C_HINT    0x17
#define C_CLI     0x07
#define C_PROMPT  0x0A

static int selected;
static int timeout_left = 5;

static inline void outb(uint16_t p, uint8_t v) {
    __asm__ volatile ("outb %0, %1" : : "a"(v), "Nd"(p));
}
static inline uint8_t inb(uint16_t p) {
    uint8_t r;
    __asm__ volatile ("inb %1, %0" : "=a"(r) : "Nd"(p));
    return r;
}

static void put(int x, int y, char c, uint8_t attr) {
    if (x < 0 || x >= COLS || y < 0 || y >= ROWS) {
        return;
    }
    VGA[y * COLS + x] = (uint16_t)((uint8_t)c | (attr << 8));
}

static void fill(uint8_t attr) {
    for (int i = 0; i < COLS * ROWS; i++) {
        VGA[i] = (uint16_t)(' ' | (attr << 8));
    }
}

static void writes(int x, int y, const char *s, uint8_t attr) {
    while (*s && x < COLS) {
        put(x++, y, *s++, attr);
    }
}

static int scmp(const char *a, const char *b) {
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return (unsigned char)*a - (unsigned char)*b;
}

static void hidecur(void) {
    outb(0x3D4, 0x0A);
    outb(0x3D5, 0x20);
}

static uint8_t rtc_sec(void) {
    outb(0x70, 0x00);
    return inb(0x71);
}

static int poll_scancode(void) {
    if (inb(0x64) & 1) {
        return inb(0x60);
    }
    return -1;
}

static const char *entries[] = {
    "PROTON 32-bit System",
    "PROTON 32-bit System (recovery)",
    "GRUB command line",
    "Reboot"
};
#define NENT 4

static void draw_box(int x, int y, int w, int h) {
    put(x, y, 201, C_BOX);
    put(x + w - 1, y, 187, C_BOX);
    put(x, y + h - 1, 200, C_BOX);
    put(x + w - 1, y + h - 1, 188, C_BOX);
    for (int i = 1; i < w - 1; i++) {
        put(x + i, y, 205, C_BOX);
        put(x + i, y + h - 1, 205, C_BOX);
    }
    for (int i = 1; i < h - 1; i++) {
        put(x, y + i, 186, C_BOX);
        put(x + w - 1, y + i, 186, C_BOX);
        for (int j = 1; j < w - 1; j++) {
            put(x + j, y + i, ' ', C_BG);
        }
    }
}

static void draw_menu(void) {
    fill(C_BG);
    writes(2, 1, "GNU GRUB  version 2.12-PROTON", C_TITLE);

    draw_box(2, 3, 76, 12);
    for (int i = 0; i < NENT; i++) {
        uint8_t a = (i == selected) ? C_SEL : C_BOX;
        for (int x = 4; x < 76; x++) {
            put(x, 5 + i, ' ', a);
        }
        if (i == selected) {
            put(4, 5 + i, '*', a);
        }
        writes(6, 5 + i, entries[i], a);
    }

    writes(4, 17, "Use the ^ and v keys to select which entry is highlighted.", C_HINT);
    writes(4, 18, "Press enter to boot the selected OS, `e' to edit the commands", C_HINT);
    writes(4, 19, "before booting or `c' for a command-line.", C_HINT);

    char line[64];
    /* "The highlighted entry will be executed automatically in Ns." */
    const char *pre = "The highlighted entry will be executed automatically in ";
    int p = 0;
    while (pre[p]) {
        line[p] = pre[p];
        p++;
    }
    line[p++] = (char)('0' + timeout_left);
    line[p++] = 's';
    line[p++] = '.';
    line[p] = 0;
    writes(4, 21, line, C_TITLE);
    writes(2, 23, "PROTON 32-bit  |  Multiboot  |  i386", C_HINT);
}

static void reboot(void) {
    outb(0x64, 0xFE);
    for (;;) {
        __asm__ volatile ("hlt");
    }
}

static int get_ascii(void) {
    /* Blocking poll, ignore releases and E0 prefix. */
    for (;;) {
        int sc = poll_scancode();
        if (sc < 0) {
            continue;
        }
        if (sc == 0xE0) {
            /* wait the follow-up */
            int n;
            do {
                n = poll_scancode();
            } while (n < 0);
            if (n & 0x80) {
                continue;
            }
            return 0x100 | n; /* extended */
        }
        if (sc & 0x80) {
            continue;
        }
        static const char map[64] = {
            0, 27, '1', '2', '3', '4', '5', '6', '7', '8', '9', '0', '-', '=', '\b',
            '\t', 'q', 'w', 'e', 'r', 't', 'y', 'u', 'i', 'o', 'p', '[', ']', '\n', 0,
            'a', 's', 'd', 'f', 'g', 'h', 'j', 'k', 'l', ';', '\'', '`', 0, '\\',
            'z', 'x', 'c', 'v', 'b', 'n', 'm', ',', '.', '/', 0, '*', 0, ' '
        };
        if (sc < 64) {
            return (unsigned char)map[sc];
        }
        return 0;
    }
}

static void cli_puts(int *x, int *y, const char *s, uint8_t a) {
    while (*s) {
        if (*s == '\n') {
            *x = 0;
            (*y)++;
            if (*y >= ROWS) {
                *y = ROWS - 1;
            }
        } else {
            put((*x)++, *y, *s, a);
            if (*x >= COLS) {
                *x = 0;
                (*y)++;
            }
        }
        s++;
    }
}

static void command_line(void) {
    fill(0x07);
    hidecur();
    int x = 0, y = 0;
    cli_puts(&x, &y,
             "GNU GRUB  version 2.12-PROTON\n"
             "Minimal BASH-like line editing is supported. For the first word, TAB\n"
             "lists possible command completions. Anywhere else TAB lists possible\n"
             "device or file completions. ESC at any time exits.\n\n",
             C_CLI);

    char buf[80];
    for (;;) {
        writes(0, y, "grub> ", C_PROMPT);
        int n = 0;
        buf[0] = 0;
        int cx = 6;
        for (int i = 6; i < COLS; i++) {
            put(i, y, ' ', C_CLI);
        }
        for (;;) {
            int k = get_ascii();
            if (k == 27) {
                return;
            }
            if (k == '\n') {
                y++;
                if (y >= ROWS - 1) {
                    y = 2;
                    fill(0x07);
                    writes(0, 0, "GNU GRUB  version 2.12-PROTON", C_CLI);
                    y = 2;
                }
                break;
            }
            if (k == '\b') {
                if (n > 0) {
                    n--;
                    buf[n] = 0;
                    cx--;
                    put(cx, y, ' ', C_CLI);
                }
                continue;
            }
            if (k > 0 && k < 127 && n < 78) {
                buf[n++] = (char)k;
                buf[n] = 0;
                put(cx++, y, (char)k, C_CLI);
            }
        }

        /* dispatch */
        int i = 0;
        while (buf[i] == ' ') i++;
        if (buf[i] == 0) {
            continue;
        }
        x = 0;
        if (scmp(buf + i, "help") == 0 || scmp(buf + i, "?") == 0) {
            cli_puts(&x, &y,
                     "commands: ls cat boot reboot halt version help multiboot\n",
                     C_CLI);
        } else if (scmp(buf + i, "version") == 0) {
            cli_puts(&x, &y, "GNU GRUB  version 2.12-PROTON  (i386-pc, Multiboot)\n", C_CLI);
        } else if (scmp(buf + i, "ls") == 0) {
            cli_puts(&x, &y, "(cd)/boot/proton.bin  (cd)/boot/grub/grub.cfg\n", C_CLI);
        } else if (scmp(buf + i, "cat") == 0 || scmp(buf + i, "cat /boot/grub/grub.cfg") == 0) {
            cli_puts(&x, &y,
                     "menuentry \"PROTON 32-bit System\" {\n"
                     "    multiboot /boot/proton.bin\n"
                     "    boot\n"
                     "}\n",
                     C_CLI);
        } else if (scmp(buf + i, "boot") == 0 ||
                   scmp(buf + i, "multiboot") == 0 ||
                   scmp(buf + i, "multiboot /boot/proton.bin") == 0) {
            cli_puts(&x, &y, "Booting PROTON...\n", C_PROMPT);
            grub_load_kernel();
        } else if (scmp(buf + i, "reboot") == 0) {
            reboot();
        } else if (scmp(buf + i, "halt") == 0) {
            cli_puts(&x, &y, "halted.\n", C_CLI);
            for (;;) {
                __asm__ volatile ("hlt");
            }
        } else {
            cli_puts(&x, &y, "error: unknown command. type help\n", 0x0C);
        }
    }
}

void grub_main(void) {
    hidecur();
    selected = 0;
    timeout_left = 5;
    draw_menu();

    uint8_t last = rtc_sec();
    int freeze = 0;

    for (;;) {
        int sc = poll_scancode();
        if (sc >= 0) {
            freeze = 1;
            if (sc == 0xE0) {
                int n;
                do {
                    n = poll_scancode();
                } while (n < 0);
                if (!(n & 0x80)) {
                    if (n == 0x48) { /* up */
                        selected = (selected + NENT - 1) % NENT;
                    } else if (n == 0x50) { /* down */
                        selected = (selected + 1) % NENT;
                    }
                    draw_menu();
                }
            } else if (!(sc & 0x80)) {
                if (sc == 0x1C) { /* enter */
                    break;
                }
                if (sc == 0x48) {
                    selected = (selected + NENT - 1) % NENT;
                    draw_menu();
                }
                if (sc == 0x50) {
                    selected = (selected + 1) % NENT;
                    draw_menu();
                }
                if (sc == 0x2E) { /* 'c' */
                    command_line();
                    draw_menu();
                }
                if (sc == 0x12) { /* 'e' — treat as boot */
                    break;
                }
            }
        }

        if (!freeze) {
            uint8_t now = rtc_sec();
            if (now != last) {
                last = now;
                if (timeout_left > 0) {
                    timeout_left--;
                    draw_menu();
                }
                if (timeout_left == 0) {
                    selected = 0;
                    break;
                }
            }
        }
    }

    if (selected == 2) {
        command_line();
        /* if CLI returns, boot anyway */
        grub_load_kernel();
    }
    if (selected == 3) {
        reboot();
    }
    /* 0 and 1 boot the kernel */
    grub_load_kernel();
}
