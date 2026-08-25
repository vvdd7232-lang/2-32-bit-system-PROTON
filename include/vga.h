#ifndef VGA_H
#define VGA_H

#include "proton.h"

void     vga_init(void);
void     vga_clear(void);
void     vga_set_color(uint8_t color);
uint8_t  vga_get_color(void);
void     vga_putchar(char c);
void     vga_write(const char *s);
void     vga_writeln(const char *s);
void     kprintf(const char *fmt, ...);
void     vga_move(int x, int y);
void     vga_get_cursor(int *x, int *y);
void     vga_set_cursor_visible(bool visible);
void     vga_put_at(int x, int y, char c, uint8_t color);
void     vga_fill_row(int y, char c, uint8_t color);
void     vga_status(const char *left, const char *right);
void     vga_enable_status(bool on);
void     klog_dump(void);
const char *klog_buffer(void);
void     vga_disable_log(bool off);

#endif
