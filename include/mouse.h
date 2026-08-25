#ifndef MOUSE_H
#define MOUSE_H

#include <stdint.h>
#include <stdbool.h>

typedef struct mouse_state {
    int16_t x;
    int16_t y;
    uint8_t buttons;   /* bit0 left, bit1 right, bit2 middle */
    bool    moved;
    bool    pressed;   /* left edge down */
    bool    released;  /* left edge up */
    bool    held;
} mouse_state_t;

void mouse_init(void);
void mouse_poll(mouse_state_t *st);
void mouse_set(int x, int y);
bool mouse_present(void);
int  mouse_x(void);
int  mouse_y(void);

#endif
