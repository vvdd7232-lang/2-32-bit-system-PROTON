#ifndef KEYBOARD_H
#define KEYBOARD_H

#include <stdint.h>
#include <stdbool.h>

#define KEY_UP        0x80
#define KEY_DOWN      0x81
#define KEY_LEFT      0x82
#define KEY_RIGHT     0x83
#define KEY_HOME      0x84
#define KEY_END       0x85
#define KEY_DELETE    0x86
#define KEY_ESC       0x1B
#define KEY_F1        0x87

void    keyboard_init(void);
int     keyboard_getchar(void);
int     keyboard_poll(void);
bool    keyboard_shift(void);
void    keyboard_flush(void);

#endif
