#include "vga.h"
#include "ports.h"
#include "string.h"

static uint16_t *const vga = (uint16_t *)VGA_MEMORY;
static int cx, cy;
static uint8_t color;
static bool status_on = true;
static bool log_to_buf = true;

#define KLOG_CAP 4096
static char klogbuf[KLOG_CAP];
static uint32_t klog_len;

static void update_hw_cursor(void) {
    uint16_t pos = (uint16_t)(cy * VGA_WIDTH + cx);
    outb(0x3D4, 0x0E);
    outb(0x3D5, (uint8_t)(pos >> 8));
    outb(0x3D4, 0x0F);
    outb(0x3D5, (uint8_t)(pos & 0xFF));
}

void vga_set_cursor_visible(bool visible) {
    outb(0x3D4, 0x0A);
    uint8_t start = inb(0x3D5);
    if (visible) {
        outb(0x3D5, start & 0x1F);
    } else {
        outb(0x3D5, start | 0x20);
    }
}

static int text_rows(void) {
    return status_on ? VGA_HEIGHT - 1 : VGA_HEIGHT;
}

static void scroll(void) {
    int rows = text_rows();
    for (int y = 1; y < rows; y++) {
        for (int x = 0; x < VGA_WIDTH; x++) {
            vga[y * VGA_WIDTH + x] = vga[(y + 1) * VGA_WIDTH + x];
        }
    }
    uint16_t blank = (uint16_t)(' ' | (color << 8));
    for (int x = 0; x < VGA_WIDTH; x++) {
        vga[(rows - 1) * VGA_WIDTH + x] = blank;
    }
}

void vga_put_at(int x, int y, char c, uint8_t col) {
    if (x < 0 || x >= VGA_WIDTH || y < 0 || y >= VGA_HEIGHT) {
        return;
    }
    vga[y * VGA_WIDTH + x] = (uint16_t)((uint8_t)c | (col << 8));
}

void vga_fill_row(int y, char c, uint8_t col) {
    for (int x = 0; x < VGA_WIDTH; x++) {
        vga_put_at(x, y, c, col);
    }
}

void vga_enable_status(bool on) {
    status_on = on;
}

void vga_status(const char *left, const char *right) {
    uint8_t bar = vga_color(COLOR_BLACK, COLOR_CYAN);
    vga_fill_row(VGA_HEIGHT - 1, ' ', bar);
    int i = 1;
    if (left) {
        while (*left && i < 50) {
            vga_put_at(i++, VGA_HEIGHT - 1, *left++, bar);
        }
    }
    if (right) {
        int n = (int)strlen(right);
        int x = VGA_WIDTH - n - 1;
        if (x < 50) {
            x = 50;
        }
        while (*right && x < VGA_WIDTH) {
            vga_put_at(x++, VGA_HEIGHT - 1, *right++, bar);
        }
    }
}

void vga_init(void) {
    color = vga_color(COLOR_LIGHT_CYAN, COLOR_BLACK);
    cx = 0;
    cy = 0;
    status_on = true;
    klog_len = 0;
    klogbuf[0] = 0;
    vga_clear();
    vga_set_cursor_visible(true);
}

void vga_clear(void) {
    uint16_t blank = (uint16_t)(' ' | (color << 8));
    int rows = text_rows();
    for (int i = 0; i < rows * VGA_WIDTH; i++) {
        vga[i] = blank;
    }
    cx = 0;
    cy = 0;
    update_hw_cursor();
}

void vga_set_color(uint8_t c) {
    color = c;
}

uint8_t vga_get_color(void) {
    return color;
}

void vga_move(int x, int y) {
    cx = x;
    cy = y;
    if (cx < 0) cx = 0;
    if (cy < 0) cy = 0;
    if (cx >= VGA_WIDTH) cx = VGA_WIDTH - 1;
    if (cy >= text_rows()) cy = text_rows() - 1;
    update_hw_cursor();
}

void vga_get_cursor(int *x, int *y) {
    if (x) *x = cx;
    if (y) *y = cy;
}

static void klog_putc(char c) {
    if (!log_to_buf) {
        return;
    }
    if (klog_len + 1 < KLOG_CAP) {
        klogbuf[klog_len++] = c;
        klogbuf[klog_len] = 0;
    }
}

void vga_disable_log(bool off) {
    log_to_buf = !off;
}

void vga_putchar(char c) {
    klog_putc(c);
    if (c == '\n') {
        cx = 0;
        cy++;
    } else if (c == '\r') {
        cx = 0;
    } else if (c == '\t') {
        cx = (cx + 4) & ~3;
    } else if (c == '\b') {
        if (cx > 0) {
            cx--;
            vga[cy * VGA_WIDTH + cx] = (uint16_t)(' ' | (color << 8));
        }
    } else {
        vga[cy * VGA_WIDTH + cx] = (uint16_t)((uint8_t)c | (color << 8));
        cx++;
    }
    if (cx >= VGA_WIDTH) {
        cx = 0;
        cy++;
    }
    if (cy >= text_rows()) {
        scroll();
        cy = text_rows() - 1;
    }
    update_hw_cursor();
}

void vga_write(const char *s) {
    while (*s) {
        vga_putchar(*s++);
    }
}

void vga_writeln(const char *s) {
    vga_write(s);
    vga_putchar('\n');
}

static void print_uint(uint32_t v, int base, int width, char pad, bool upper) {
    char tmp[12];
    const char *digits = upper ? "0123456789ABCDEF" : "0123456789abcdef";
    int i = 0;
    if (v == 0) {
        tmp[i++] = '0';
    }
    while (v && i < 11) {
        tmp[i++] = digits[v % (uint32_t)base];
        v /= (uint32_t)base;
    }
    while (i < width) {
        tmp[i++] = pad;
    }
    while (i--) {
        vga_putchar(tmp[i]);
    }
}

void kprintf(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    while (*fmt) {
        if (*fmt != '%') {
            vga_putchar(*fmt++);
            continue;
        }
        fmt++;
        char pad = ' ';
        int width = 0;
        if (*fmt == '0') {
            pad = '0';
            fmt++;
        }
        while (*fmt >= '0' && *fmt <= '9') {
            width = width * 10 + (*fmt - '0');
            fmt++;
        }
        switch (*fmt) {
        case 's': {
            const char *s = va_arg(ap, const char *);
            if (!s) s = "(null)";
            vga_write(s);
            break;
        }
        case 'c':
            vga_putchar((char)va_arg(ap, int));
            break;
        case 'd':
        case 'i': {
            int32_t v = va_arg(ap, int32_t);
            if (v < 0) {
                vga_putchar('-');
                print_uint((uint32_t)(-v), 10, width, pad, false);
            } else {
                print_uint((uint32_t)v, 10, width, pad, false);
            }
            break;
        }
        case 'u':
            print_uint(va_arg(ap, uint32_t), 10, width, pad, false);
            break;
        case 'x':
            print_uint(va_arg(ap, uint32_t), 16, width, pad, false);
            break;
        case 'X':
            print_uint(va_arg(ap, uint32_t), 16, width, pad, true);
            break;
        case 'p':
            vga_write("0x");
            print_uint(va_arg(ap, uint32_t), 16, 8, '0', false);
            break;
        case '%':
            vga_putchar('%');
            break;
        default:
            vga_putchar('%');
            vga_putchar(*fmt);
            break;
        }
        if (*fmt) {
            fmt++;
        }
    }
    va_end(ap);
}

void klog_dump(void) {
    vga_write(klogbuf);
}

const char *klog_buffer(void) {
    return klogbuf;
}
