#include "pic.h"
#include "ports.h"

#define PIC1         0x20
#define PIC2         0xA0
#define PIC1_CMD     PIC1
#define PIC1_DATA    (PIC1 + 1)
#define PIC2_CMD     PIC2
#define PIC2_DATA    (PIC2 + 1)
#define ICW1_INIT    0x10
#define ICW1_ICW4    0x01
#define ICW4_8086    0x01

void pic_remap(void) {
    uint8_t a1 = inb(PIC1_DATA);
    uint8_t a2 = inb(PIC2_DATA);

    outb(PIC1_CMD, ICW1_INIT | ICW1_ICW4);
    io_wait();
    outb(PIC2_CMD, ICW1_INIT | ICW1_ICW4);
    io_wait();
    outb(PIC1_DATA, 0x20); /* IRQ 0-7  -> 32-39 */
    io_wait();
    outb(PIC2_DATA, 0x28); /* IRQ 8-15 -> 40-47 */
    io_wait();
    outb(PIC1_DATA, 4);
    io_wait();
    outb(PIC2_DATA, 2);
    io_wait();
    outb(PIC1_DATA, ICW4_8086);
    io_wait();
    outb(PIC2_DATA, ICW4_8086);
    io_wait();

    outb(PIC1_DATA, a1);
    outb(PIC2_DATA, a2);

    /* PIT, keyboard, cascade (for IRQ8-15). Mouse IRQ12 unmasked in mouse_init. */
    outb(PIC1_DATA, 0xF8);
    outb(PIC2_DATA, 0xFF);
}

void pic_send_eoi(uint8_t irq) {
    if (irq >= 8) {
        outb(PIC2_CMD, 0x20);
    }
    outb(PIC1_CMD, 0x20);
}

void pic_set_mask(uint8_t irq, bool masked) {
    uint16_t port;
    uint8_t  value;
    if (irq < 8) {
        port = PIC1_DATA;
    } else {
        port = PIC2_DATA;
        irq = (uint8_t)(irq - 8);
    }
    value = inb(port);
    if (masked) {
        value = (uint8_t)(value | (1u << irq));
    } else {
        value = (uint8_t)(value & ~(1u << irq));
    }
    outb(port, value);
}
