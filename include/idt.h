#ifndef IDT_H
#define IDT_H

#include "proton.h"

typedef struct registers {
    uint32_t ds;
    uint32_t edi, esi, ebp, esp, ebx, edx, ecx, eax;
    uint32_t int_no, err_code;
    uint32_t eip, cs, eflags, useresp, ss;
} registers_t;

typedef void (*isr_fn_t)(registers_t *regs);

void idt_init(void);
void irq_install_handler(int irq, isr_fn_t handler);
void irq_uninstall_handler(int irq);

void isr_handler(registers_t *regs);
void irq_handler(registers_t *regs);

void isr0(void);  void isr1(void);  void isr2(void);  void isr3(void);
void isr4(void);  void isr5(void);  void isr6(void);  void isr7(void);
void isr8(void);  void isr9(void);  void isr10(void); void isr11(void);
void isr12(void); void isr13(void); void isr14(void); void isr15(void);
void isr16(void); void isr17(void); void isr18(void); void isr19(void);
void isr20(void); void isr21(void); void isr22(void); void isr23(void);
void isr24(void); void isr25(void); void isr26(void); void isr27(void);
void isr28(void); void isr29(void); void isr30(void); void isr31(void);

void irq0(void);  void irq1(void);  void irq2(void);  void irq3(void);
void irq4(void);  void irq5(void);  void irq6(void);  void irq7(void);
void irq8(void);  void irq9(void);  void irq10(void); void irq11(void);
void irq12(void); void irq13(void); void irq14(void); void irq15(void);

#endif
