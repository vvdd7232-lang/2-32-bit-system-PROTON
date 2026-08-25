#ifndef PROTON_H
#define PROTON_H

#include <stdint.h>
#include <stddef.h>
#include <stdarg.h>
#include <stdbool.h>

#define PROTON_NAME        "PROTON"
#define PROTON_VERSION     "1.0.0"
#define PROTON_CODENAME    "Nucleus"
#define PROTON_ARCH        "i386"
#define PROTON_BITS        32
#define PROTON_YEAR        "2026"
#define PROTON_BOOTLOADER  "GNU GRUB 2.12-PROTON"

#define VGA_WIDTH   80
#define VGA_HEIGHT  25
#define VGA_MEMORY  0xB8000

enum {
    COLOR_BLACK         = 0,
    COLOR_BLUE          = 1,
    COLOR_GREEN         = 2,
    COLOR_CYAN          = 3,
    COLOR_RED           = 4,
    COLOR_MAGENTA       = 5,
    COLOR_BROWN         = 6,
    COLOR_LIGHT_GRAY    = 7,
    COLOR_DARK_GRAY     = 8,
    COLOR_LIGHT_BLUE    = 9,
    COLOR_LIGHT_GREEN   = 10,
    COLOR_LIGHT_CYAN    = 11,
    COLOR_LIGHT_RED     = 12,
    COLOR_LIGHT_MAGENTA = 13,
    COLOR_YELLOW        = 14,
    COLOR_WHITE         = 15
};

static inline uint8_t vga_color(int fg, int bg) {
    return (uint8_t)(fg | (bg << 4));
}

#define IRQ0_VECTOR  32
#define IRQ1_VECTOR  33

void kpanic(const char *msg);
void klog(const char *fmt, ...);

#endif
