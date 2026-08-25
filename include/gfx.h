#ifndef PROTON_GFX_H
#define PROTON_GFX_H

#include "proton.h"

#define GFX_W 320
#define GFX_H 200

#define VMODE_PORT  0x00007E00u
#define VPAL_PORT   0x00007E10u
#define VMOUSE_PORT 0x00007F00u

#define C_BLACK     0
#define C_NAVY      1
#define C_GREEN     2
#define C_TEAL      3
#define C_MAROON    4
#define C_PURPLE    5
#define C_BROWN     6
#define C_SILVER    7
#define C_GRAY      8
#define C_BLUE      9
#define C_LIME      10
#define C_CYAN      11
#define C_RED       12
#define C_PINK      13
#define C_YELLOW    14
#define C_WHITE     15
#define C_BG        16
#define C_BG2       17
#define C_PANEL     18
#define C_PANEL2    19
#define C_ACCENT    20
#define C_ACCENT2   21
#define C_TITLE     22
#define C_SHADOW    23
#define C_HOT       24
#define C_ICON      25

void     gfx_set_mode13(void);
void     gfx_set_text(void);
int      gfx_mode(void);
void     gfx_clear(uint8_t color);
void     gfx_put(int x, int y, uint8_t color);
uint8_t  gfx_get(int x, int y);
void     gfx_hline(int x, int y, int w, uint8_t color);
void     gfx_vline(int x, int y, int h, uint8_t color);
void     gfx_fill(int x, int y, int w, int h, uint8_t color);
void     gfx_rect(int x, int y, int w, int h, uint8_t color);
void     gfx_char(int x, int y, char c, uint8_t fg, uint8_t bg);
void     gfx_text(int x, int y, const char *s, uint8_t fg, uint8_t bg);
int      gfx_text_width(const char *s);

#endif /* PROTON_GFX_H */
