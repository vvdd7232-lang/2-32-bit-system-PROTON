#include "proton.h"
#include "multiboot.h"
#include "vga.h"
#include "gdt.h"
#include "idt.h"
#include "pit.h"
#include "keyboard.h"
#include "mouse.h"
#include "memory.h"
#include "shell.h"
#include "fs.h"
#include "cpu.h"
#include "ports.h"
#include "string.h"

extern uint32_t _kernel_start;
extern uint32_t _kernel_end;

void kpanic(const char *msg) {
    vga_set_color(vga_color(COLOR_WHITE, COLOR_RED));
    kprintf("\n*** PANIC: %s ***\n", msg ? msg : "unknown");
    cpu_cli();
    for (;;) {
        cpu_halt();
    }
}

static void banner(void) {
    vga_set_color(vga_color(COLOR_LIGHT_CYAN, COLOR_BLACK));
    kprintf("\n");
    kprintf("  ####   ####    ###   #####   ###   #   #\n");
    kprintf("  #   #  #   #  #   #    #    #   #  ##  #\n");
    kprintf("  ####   ####   #   #    #    #   #  # # #\n");
    kprintf("  #      #  #   #   #    #    #   #  #  ##\n");
    kprintf("  #      #   #   ###     #     ###   #   #\n");
    kprintf("\n");
    vga_set_color(vga_color(COLOR_WHITE, COLOR_BLACK));
    kprintf("  %s 32-bit System  v%s  \"%s\"\n",
            PROTON_NAME, PROTON_VERSION, PROTON_CODENAME);
    vga_set_color(vga_color(COLOR_DARK_GRAY, COLOR_BLACK));
    kprintf("  Multiboot / GNU GRUB  -  i386 protected mode\n\n");
}

void kmain(uint32_t magic, multiboot_info_t *mbi) {
    vga_init();
    vga_enable_status(false);

    banner();

    kprintf("[boot] kernel %p .. %p  (%u bytes)\n",
            (void *)&_kernel_start, (void *)&_kernel_end,
            (uint32_t)&_kernel_end - (uint32_t)&_kernel_start);

    if (magic == MULTIBOOT_BOOTLOADER_MAGIC) {
        vga_set_color(vga_color(COLOR_LIGHT_GREEN, COLOR_BLACK));
        kprintf("[boot] Multiboot magic OK (0x%X) - loaded by GRUB\n", magic);
    } else {
        vga_set_color(vga_color(COLOR_YELLOW, COLOR_BLACK));
        kprintf("[boot] Multiboot magic 0x%X (not GRUB? continuing)\n", magic);
    }
    vga_set_color(vga_color(COLOR_LIGHT_GRAY, COLOR_BLACK));

    if (mbi) {
        if (mbi->flags & MULTIBOOT_INFO_LOADER_NAME) {
            kprintf("[boot] bootloader : %s\n", (const char *)mbi->boot_loader_name);
        } else {
            kprintf("[boot] bootloader : GNU GRUB (name not provided)\n");
        }
        if (mbi->flags & MULTIBOOT_INFO_CMDLINE) {
            kprintf("[boot] cmdline    : %s\n", (const char *)mbi->cmdline);
        }
        if (mbi->flags & MULTIBOOT_INFO_MEMORY) {
            kprintf("[boot] mem_lower  : %u KiB\n", mbi->mem_lower);
            kprintf("[boot] mem_upper  : %u KiB\n", mbi->mem_upper);
        }
    }

    kprintf("[boot] loading GDT...\n");
    gdt_init();
    kprintf("[boot] GDT  08:code  10:data  (32-bit flat)\n");

    kprintf("[boot] loading IDT + remapping PIC...\n");
    idt_init();

    kprintf("[boot] PIT 100 Hz, keyboard IRQ1, PS/2 mouse...\n");
    pit_init(100);
    keyboard_init();
    mouse_init();
    if (mouse_present()) {
        kprintf("[boot] PS/2 mouse online (IRQ12, 8042 AUX)\n");
    } else {
        kprintf("[boot] PS/2 mouse missing (host tablet 0x7F00 ok)\n");
    }

    kprintf("[boot] heap allocator...\n");
    memory_init(mbi);

    kprintf("[boot] ramfs...\n");
    fs_init();

    char vendor[13];
    cpu_vendor(vendor);
    kprintf("[boot] CPU vendor %s\n", vendor);
    kprintf("[boot] interrupts on\n");
    cpu_sti();

    vga_set_color(vga_color(COLOR_LIGHT_GREEN, COLOR_BLACK));
    kprintf("[boot] PROTON ready. %u KiB reported, heap at %p\n\n",
            memory_total_kb(), (void *)&_kernel_end);
    vga_set_color(vga_color(COLOR_LIGHT_CYAN, COLOR_BLACK));

    vga_enable_status(true);
    vga_status("PROTON 32-bit  |  help  snake  about", "i386 / GRUB");

    shell_init();
    shell_run();

    kpanic("shell returned");
}
