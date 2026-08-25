#include "mouse.h"
#include "gfx.h"
#include "idt.h"
#include "pic.h"
#include "ports.h"

#define HOST ((volatile uint8_t *)VMOUSE_PORT)
#define WAIT_SPINS 80000

static volatile int16_t mx = 160, my = 100;
static volatile uint8_t buttons;
static volatile uint8_t prev_buttons;
static volatile bool ev_moved;
static volatile bool ev_press;
static volatile bool ev_release;
static volatile bool present;

static uint8_t pkt[3];
static uint8_t pkt_i;
static uint8_t last_host_seq;

static int wait_write(void) {
    for (int i = 0; i < WAIT_SPINS; i++) {
        if (!(inb(0x64) & 2)) {
            return 0;
        }
    }
    return -1;
}

static int wait_read(void) {
    for (int i = 0; i < WAIT_SPINS; i++) {
        if (inb(0x64) & 1) {
            return 0;
        }
    }
    return -1;
}

static int read_data(void) {
    if (wait_read() < 0) {
        return -1;
    }
    return (int)inb(0x60);
}

static int write_cmd(uint8_t cmd) {
    if (wait_write() < 0) {
        return -1;
    }
    outb(0x64, cmd);
    return 0;
}

static int write_data(uint8_t data) {
    if (wait_write() < 0) {
        return -1;
    }
    outb(0x60, data);
    return 0;
}

static int mouse_cmd(uint8_t cmd) {
    if (write_cmd(0xD4) < 0) {
        return -1;
    }
    if (write_data(cmd) < 0) {
        return -1;
    }
    int ack = read_data();
    return (ack == 0xFA) ? 0 : -1;
}

static void apply_delta(int dx, int dy, uint8_t btn) {
    int nx = (int)mx + dx;
    int ny = (int)my + dy;
    if (nx < 0) nx = 0;
    if (ny < 0) ny = 0;
    if (nx > GFX_W - 1) nx = GFX_W - 1;
    if (ny > GFX_H - 1) ny = GFX_H - 1;
    if (nx != mx || ny != my) {
        mx = (int16_t)nx;
        my = (int16_t)ny;
        ev_moved = true;
    }
    if ((btn & 1) && !(prev_buttons & 1)) {
        ev_press = true;
    }
    if (!(btn & 1) && (prev_buttons & 1)) {
        ev_release = true;
    }
    prev_buttons = btn;
    buttons = btn;
}

static void feed_byte(uint8_t b) {
    if (pkt_i == 0 && (b & 0x08) == 0) {
        return; /* wait for aligned first byte */
    }
    pkt[pkt_i++] = b;
    if (pkt_i < 3) {
        return;
    }
    pkt_i = 0;

    int dx = pkt[1];
    int dy = pkt[2];
    if (pkt[0] & 0x10) {
        dx |= ~0xFF;
    }
    if (pkt[0] & 0x20) {
        dy |= ~0xFF;
    }
    if (pkt[0] & 0x40) {
        dx = 0;
    }
    if (pkt[0] & 0x80) {
        dy = 0;
    }
    /* PS/2 Y is up-positive; screen Y is down-positive. */
    apply_delta(dx, -dy, (uint8_t)(pkt[0] & 7));
}

static void mouse_irq(registers_t *regs) {
    (void)regs;
    uint8_t st = inb(0x64);
    if ((st & 0x21) == 0x21) {
        feed_byte(inb(0x60));
    }
}

static void drain_aux(void) {
    int n = 48;
    while (n-- && (inb(0x64) & 0x21) == 0x21) {
        feed_byte(inb(0x60));
    }
}

static void drain_any(void) {
    int n = 32;
    while (n-- && (inb(0x64) & 1)) {
        (void)inb(0x60);
    }
}

static bool hw_init(void) {
    drain_any();
    if (write_cmd(0xA8) < 0) { /* enable aux device */
        return false;
    }
    if (write_cmd(0x20) < 0) { /* read controller command byte */
        return false;
    }
    int cfg = read_data();
    if (cfg < 0) {
        return false;
    }
    cfg |= 0x02;   /* enable IRQ12 */
    cfg &= ~0x20;  /* enable aux clock */
    if (write_cmd(0x60) < 0 || write_data((uint8_t)cfg) < 0) {
        return false;
    }
    if (mouse_cmd(0xF6) < 0) { /* defaults */
        return false;
    }
    if (mouse_cmd(0xF4) < 0) { /* enable streaming */
        return false;
    }
    return true;
}

void mouse_init(void) {
    mx = 160;
    my = 100;
    buttons = 0;
    prev_buttons = 0;
    ev_moved = ev_press = ev_release = false;
    pkt_i = 0;
    last_host_seq = HOST[5];
    present = false;

    HOST[0] = (uint8_t)(mx & 0xFF);
    HOST[1] = (uint8_t)((mx >> 8) & 0xFF);
    HOST[2] = (uint8_t)(my & 0xFF);
    HOST[3] = (uint8_t)((my >> 8) & 0xFF);
    HOST[4] = 0;

    if (hw_init()) {
        irq_install_handler(12, mouse_irq);
        pic_set_mask(2, false);   /* cascade, required for IRQ8-15 */
        pic_set_mask(12, false);
        present = true;
    }
}

void mouse_set(int x, int y) {
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x > GFX_W - 1) x = GFX_W - 1;
    if (y > GFX_H - 1) y = GFX_H - 1;
    if (x != mx || y != my) {
        mx = (int16_t)x;
        my = (int16_t)y;
        ev_moved = true;
    }
}

bool mouse_present(void) {
    return present;
}

int mouse_x(void) {
    return mx;
}

int mouse_y(void) {
    return my;
}

void mouse_poll(mouse_state_t *st) {
    /* Host tablet (live preview) — used only if 8042 init failed. */
    if (!present) {
        uint8_t seq = HOST[5];
        if (seq != last_host_seq) {
            int16_t nx = (int16_t)(HOST[0] | ((uint16_t)HOST[1] << 8));
            int16_t ny = (int16_t)(HOST[2] | ((uint16_t)HOST[3] << 8));
            uint8_t btn = HOST[4];
            last_host_seq = seq;
            apply_delta((int)nx - (int)mx, (int)ny - (int)my, btn);
        }
    }

    cpu_cli();
    drain_aux();
    st->x = mx;
    st->y = my;
    st->buttons = buttons;
    st->moved = ev_moved;
    st->pressed = ev_press;
    st->released = ev_release;
    st->held = (buttons & 1) != 0;
    ev_moved = false;
    ev_press = false;
    ev_release = false;
    cpu_sti();
}
