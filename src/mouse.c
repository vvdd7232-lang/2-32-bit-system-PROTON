#include "mouse.h"
#include "gfx.h"
#include "ports.h"

#define HOST ((volatile uint8_t *)VMOUSE_PORT)

static int16_t mx = 160, my = 100;
static uint8_t last_seq;
static uint8_t last_buttons;

static int kbd_wait_out(int spins) {
    while (spins-- > 0) {
        if (!(inb(0x64) & 2)) {
            return 0;
        }
    }
    return -1;
}

void mouse_init(void) {
    mx = 160;
    my = 100;
    last_seq = HOST[5];
    last_buttons = 0;
    HOST[0] = (uint8_t)(mx & 0xFF);
    HOST[1] = (uint8_t)((mx >> 8) & 0xFF);
    HOST[2] = (uint8_t)(my & 0xFF);
    HOST[3] = (uint8_t)((my >> 8) & 0xFF);
    HOST[4] = 0;
    /* Try to enable PS/2 aux, but never hang if there is no mouse. */
    if (kbd_wait_out(20000) == 0) {
        outb(0x64, 0xA8);
    }
}

void mouse_set(int x, int y) {
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x > GFX_W - 1) x = GFX_W - 1;
    if (y > GFX_H - 1) y = GFX_H - 1;
    mx = (int16_t)x;
    my = (int16_t)y;
}

void mouse_poll(mouse_state_t *st) {
    uint8_t seq = HOST[5];
    uint8_t buttons = HOST[4];
    bool moved = false;
    bool clicked = false;

    if (seq != last_seq) {
        int16_t nx = (int16_t)(HOST[0] | (HOST[1] << 8));
        int16_t ny = (int16_t)(HOST[2] | (HOST[3] << 8));
        mouse_set(nx, ny);
        last_seq = seq;
        moved = true;
        if ((buttons & 1) && !(last_buttons & 1)) {
            clicked = true;
        }
        last_buttons = buttons;
    }

    /* Drain only AUX (mouse) bytes — never steal keyboard scancodes. */
    int safety = 8;
    while (safety-- && (inb(0x64) & 0x21) == 0x21) {
        (void)inb(0x60);
    }

    st->x = mx;
    st->y = my;
    st->buttons = last_buttons;
    st->moved = moved;
    st->clicked = clicked;
}
