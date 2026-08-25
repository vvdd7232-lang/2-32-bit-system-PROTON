#include "idt.h"
#include "pic.h"
#include "vga.h"
#include "ports.h"

struct idt_entry {
    uint16_t base_low;
    uint16_t sel;
    uint8_t  always0;
    uint8_t  flags;
    uint16_t base_high;
} __attribute__((packed));

struct idt_ptr {
    uint16_t limit;
    uint32_t base;
} __attribute__((packed));

static struct idt_entry idt[256];
static struct idt_ptr   idtp;
static isr_fn_t         irq_handlers[16];

static void idt_set(int n, uint32_t handler, uint16_t sel, uint8_t flags) {
    idt[n].base_low  = (uint16_t)(handler & 0xFFFF);
    idt[n].base_high = (uint16_t)((handler >> 16) & 0xFFFF);
    idt[n].sel       = sel;
    idt[n].always0   = 0;
    idt[n].flags     = flags;
}

void irq_install_handler(int irq, isr_fn_t handler) {
    if (irq >= 0 && irq < 16) {
        irq_handlers[irq] = handler;
    }
}

void irq_uninstall_handler(int irq) {
    if (irq >= 0 && irq < 16) {
        irq_handlers[irq] = 0;
    }
}

static const char *exceptions[] = {
    "Divide by zero",
    "Debug",
    "Non-maskable interrupt",
    "Breakpoint",
    "Overflow",
    "Bound range exceeded",
    "Invalid opcode",
    "Device not available",
    "Double fault",
    "Coprocessor segment overrun",
    "Invalid TSS",
    "Segment not present",
    "Stack-segment fault",
    "General protection fault",
    "Page fault",
    "Reserved",
    "x87 floating-point",
    "Alignment check",
    "Machine check",
    "SIMD floating-point",
    "Virtualization",
    "Control protection",
    "Reserved", "Reserved", "Reserved", "Reserved",
    "Reserved", "Reserved", "Reserved", "Reserved",
    "Security exception",
    "Reserved"
};

void isr_handler(registers_t *regs) {
    vga_set_color(vga_color(COLOR_WHITE, COLOR_RED));
    kprintf("\n*** PROTON KERNEL PANIC ***\n");
    if (regs->int_no < 32) {
        kprintf("Exception: %s (%u)\n", exceptions[regs->int_no], regs->int_no);
    } else {
        kprintf("Unknown interrupt: %u\n", regs->int_no);
    }
    kprintf("err=%u eip=%p eax=%p ebx=%p ecx=%p edx=%p\n",
            regs->err_code, (void *)regs->eip,
            (void *)regs->eax, (void *)regs->ebx,
            (void *)regs->ecx, (void *)regs->edx);
    kprintf("esi=%p edi=%p ebp=%p esp=%p cs=%x eflags=%x\n",
            (void *)regs->esi, (void *)regs->edi,
            (void *)regs->ebp, (void *)regs->esp,
            regs->cs, regs->eflags);
    cpu_cli();
    for (;;) {
        cpu_halt();
    }
}

void irq_handler(registers_t *regs) {
    uint32_t irq = regs->int_no - 32;
    if (irq < 16 && irq_handlers[irq]) {
        irq_handlers[irq](regs);
    }
    pic_send_eoi((uint8_t)irq);
}

void idt_init(void) {
    for (int i = 0; i < 256; i++) {
        idt_set(i, 0, 0, 0);
    }
    for (int i = 0; i < 16; i++) {
        irq_handlers[i] = 0;
    }

    idt_set(0,  (uint32_t)isr0,  0x08, 0x8E);
    idt_set(1,  (uint32_t)isr1,  0x08, 0x8E);
    idt_set(2,  (uint32_t)isr2,  0x08, 0x8E);
    idt_set(3,  (uint32_t)isr3,  0x08, 0x8E);
    idt_set(4,  (uint32_t)isr4,  0x08, 0x8E);
    idt_set(5,  (uint32_t)isr5,  0x08, 0x8E);
    idt_set(6,  (uint32_t)isr6,  0x08, 0x8E);
    idt_set(7,  (uint32_t)isr7,  0x08, 0x8E);
    idt_set(8,  (uint32_t)isr8,  0x08, 0x8E);
    idt_set(9,  (uint32_t)isr9,  0x08, 0x8E);
    idt_set(10, (uint32_t)isr10, 0x08, 0x8E);
    idt_set(11, (uint32_t)isr11, 0x08, 0x8E);
    idt_set(12, (uint32_t)isr12, 0x08, 0x8E);
    idt_set(13, (uint32_t)isr13, 0x08, 0x8E);
    idt_set(14, (uint32_t)isr14, 0x08, 0x8E);
    idt_set(15, (uint32_t)isr15, 0x08, 0x8E);
    idt_set(16, (uint32_t)isr16, 0x08, 0x8E);
    idt_set(17, (uint32_t)isr17, 0x08, 0x8E);
    idt_set(18, (uint32_t)isr18, 0x08, 0x8E);
    idt_set(19, (uint32_t)isr19, 0x08, 0x8E);
    idt_set(20, (uint32_t)isr20, 0x08, 0x8E);
    idt_set(21, (uint32_t)isr21, 0x08, 0x8E);
    idt_set(22, (uint32_t)isr22, 0x08, 0x8E);
    idt_set(23, (uint32_t)isr23, 0x08, 0x8E);
    idt_set(24, (uint32_t)isr24, 0x08, 0x8E);
    idt_set(25, (uint32_t)isr25, 0x08, 0x8E);
    idt_set(26, (uint32_t)isr26, 0x08, 0x8E);
    idt_set(27, (uint32_t)isr27, 0x08, 0x8E);
    idt_set(28, (uint32_t)isr28, 0x08, 0x8E);
    idt_set(29, (uint32_t)isr29, 0x08, 0x8E);
    idt_set(30, (uint32_t)isr30, 0x08, 0x8E);
    idt_set(31, (uint32_t)isr31, 0x08, 0x8E);

    pic_remap();

    idt_set(32, (uint32_t)irq0,  0x08, 0x8E);
    idt_set(33, (uint32_t)irq1,  0x08, 0x8E);
    idt_set(34, (uint32_t)irq2,  0x08, 0x8E);
    idt_set(35, (uint32_t)irq3,  0x08, 0x8E);
    idt_set(36, (uint32_t)irq4,  0x08, 0x8E);
    idt_set(37, (uint32_t)irq5,  0x08, 0x8E);
    idt_set(38, (uint32_t)irq6,  0x08, 0x8E);
    idt_set(39, (uint32_t)irq7,  0x08, 0x8E);
    idt_set(40, (uint32_t)irq8,  0x08, 0x8E);
    idt_set(41, (uint32_t)irq9,  0x08, 0x8E);
    idt_set(42, (uint32_t)irq10, 0x08, 0x8E);
    idt_set(43, (uint32_t)irq11, 0x08, 0x8E);
    idt_set(44, (uint32_t)irq12, 0x08, 0x8E);
    idt_set(45, (uint32_t)irq13, 0x08, 0x8E);
    idt_set(46, (uint32_t)irq14, 0x08, 0x8E);
    idt_set(47, (uint32_t)irq15, 0x08, 0x8E);

    idtp.limit = (uint16_t)(sizeof(idt) - 1);
    idtp.base  = (uint32_t)&idt;
    __asm__ volatile ("lidt %0" : : "m"(idtp));
}
