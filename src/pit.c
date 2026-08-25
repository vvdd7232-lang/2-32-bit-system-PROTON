#include "pit.h"
#include "idt.h"
#include "ports.h"

static volatile uint32_t ticks;
static uint32_t hz = 100;

static void pit_callback(registers_t *regs) {
    (void)regs;
    ticks++;
}

void pit_init(uint32_t frequency) {
    hz = frequency ? frequency : 100;
    ticks = 0;
    uint32_t divisor = 1193182u / hz;
    outb(0x43, 0x36);
    outb(0x40, (uint8_t)(divisor & 0xFF));
    outb(0x40, (uint8_t)((divisor >> 8) & 0xFF));
    irq_install_handler(0, pit_callback);
}

uint32_t pit_ticks(void) {
    return ticks;
}

uint32_t pit_uptime_ms(void) {
    return (ticks * 1000u) / hz;
}

void pit_sleep(uint32_t ms) {
    uint32_t target = pit_uptime_ms() + ms;
    while (pit_uptime_ms() < target) {
        cpu_halt();
    }
}
