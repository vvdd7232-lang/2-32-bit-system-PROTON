#include "shell.h"
#include "vga.h"
#include "keyboard.h"
#include "string.h"
#include "memory.h"
#include "pit.h"
#include "rtc.h"
#include "cpu.h"
#include "fs.h"
#include "snake.h"
#include "gui.h"
#include "ports.h"
#include "proton.h"

#define LINE_MAX 128
#define HIST_MAX 8

static char hist[HIST_MAX][LINE_MAX];
static int hist_n;
static uint8_t user_color;

static void prompt(void) {
    vga_set_color(vga_color(COLOR_LIGHT_GREEN, COLOR_BLACK));
    vga_write("proton");
    vga_set_color(vga_color(COLOR_DARK_GRAY, COLOR_BLACK));
    vga_write("@");
    vga_set_color(vga_color(COLOR_LIGHT_CYAN, COLOR_BLACK));
    vga_write("i386");
    vga_set_color(vga_color(COLOR_WHITE, COLOR_BLACK));
    vga_write(":~# ");
    vga_set_color(user_color);
}

void shell_logo(void) {
    vga_set_color(vga_color(COLOR_LIGHT_CYAN, COLOR_BLACK));
    kprintf("  +==============================================+\n");
    kprintf("  |   P R O T O N     32-bit System              |\n");
    kprintf("  |   v%s  \"%s\"   GRUB Multiboot        |\n",
            PROTON_VERSION, PROTON_CODENAME);
    kprintf("  +==============================================+\n");
    vga_set_color(user_color);
}

static void cmd_help(void) {
    kprintf("PROTON shell -- commands\n");
    kprintf("  help              this list\n");
    kprintf("  about / version   system identity\n");
    kprintf("  logo              draw the banner\n");
    kprintf("  clear / cls       clear screen\n");
    kprintf("  echo TEXT         print text\n");
    kprintf("  uname             kernel name\n");
    kprintf("  date              CMOS RTC\n");
    kprintf("  uptime            time since boot\n");
    kprintf("  ticks             PIT tick counter\n");
    kprintf("  cpu               CPUID\n");
    kprintf("  mem / free        memory map & heap\n");
    kprintf("  ls                list ramfs\n");
    kprintf("  cat FILE          print file\n");
    kprintf("  write FILE TEXT   create/overwrite file\n");
    kprintf("  rm FILE           delete file\n");
    kprintf("  hexdump FILE      hex dump of file\n");
    kprintf("  calc A +|-|*|/ B  32-bit integer math\n");
    kprintf("  peek ADDR         read a dword (hex)\n");
    kprintf("  dmesg             kernel boot log\n");
    kprintf("  ps                kernel threads\n");
    kprintf("  color N           set fg color 0-15\n");
    kprintf("  gui               VGA graphics desktop (mode 13h)\n");
    kprintf("  snake             game\n");
    kprintf("  fortune           a short quote\n");
    kprintf("  cowsay TEXT       important cow\n");
    kprintf("  grub              bootloader info\n");
    kprintf("  test              self-check\n");
    kprintf("  sleep MS          wait\n");
    kprintf("  reboot / halt     reset or stop CPU\n");
}

static void cmd_about(void) {
    kprintf("%s 32-bit System  version %s  (%s)\n",
            PROTON_NAME, PROTON_VERSION, PROTON_CODENAME);
    kprintf("architecture : %s (%d-bit protected mode)\n", PROTON_ARCH, PROTON_BITS);
    kprintf("bootloader   : %s\n", PROTON_BOOTLOADER);
    kprintf("console      : VGA 80x25 text, Mode 13h GUI (gui)\n");
    kprintf("interrupts   : IDT + PIC 8259 + PIT 100Hz + PS/2 kbd/mouse\n");
    kprintf("memory       : Multiboot mmap, first-fit heap\n");
    kprintf("year         : %s\n", PROTON_YEAR);
}

static void skip_ws(const char **p) {
    while (**p == ' ' || **p == '\t') {
        (*p)++;
    }
}

static void reboot(void) {
    kprintf("rebooting via 8042...\n");
    cpu_cli();
    /* drain */
    for (int i = 0; i < 1000; i++) {
        if (inb(0x64) & 1) {
            inb(0x60);
        }
    }
    outb(0x64, 0xFE);
    /* triple fault fallback */
    struct {
        uint16_t limit;
        uint32_t base;
    } __attribute__((packed)) empty = {0, 0};
    __asm__ volatile ("lidt %0" : : "m"(empty));
    __asm__ volatile ("int $0");
}

static void halt(void) {
    kprintf("CPU halted. It is now safe to power off.\n");
    cpu_cli();
    for (;;) {
        cpu_halt();
    }
}

static void cmd_calc(const char *args) {
    skip_ws(&args);
    int a = atoi(args);
    while (*args && *args != ' ' && *args != '+' && *args != '-' &&
           *args != '*' && *args != '/') {
        args++;
    }
    skip_ws(&args);
    char op = *args;
    if (op) {
        args++;
    }
    skip_ws(&args);
    int b = atoi(args);
    int r = 0;
    switch (op) {
    case '+': r = a + b; break;
    case '-': r = a - b; break;
    case '*': r = a * b; break;
    case '/':
        if (b == 0) {
            kprintf("division by zero\n");
            return;
        }
        r = a / b;
        break;
    default:
        kprintf("usage: calc 12 + 30\n");
        return;
    }
    kprintf("%d %c %d = %d\n", a, op, b, r);
}

static void cmd_cowsay(const char *msg) {
    if (!*msg) {
        msg = "PROTON";
    }
    int n = (int)strlen(msg);
    vga_putchar(' ');
    for (int i = 0; i < n + 2; i++) vga_putchar('_');
    kprintf("\n< %s >\n ", msg);
    for (int i = 0; i < n + 2; i++) vga_putchar('-');
    kprintf("\n        \\   ^__^\n");
    kprintf("         \\  (oo)\\_______\n");
    kprintf("            (__)\\       )\\/\\\n");
    kprintf("                ||----w |\n");
    kprintf("                ||     ||\n");
}

static void cmd_fortune(void) {
    static const char *q[] = {
        "A proton never forgets its charge.",
        "32 bits ought to be enough for anybody. -- PROTON, 2026",
        "GRUB loads you. You load the world.",
        "Protected mode: because real mode had no boundaries.",
        "There is no cloud. It is just someone else's IDT.",
        "Have you tried turning the PIC off and on again?",
        "In space, nobody can hear your triple fault."
    };
    uint32_t i = pit_ticks() % 7u;
    kprintf("%s\n", q[i]);
}

static uint32_t parse_hex(const char *s) {
    uint32_t v = 0;
    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        s += 2;
    }
    while (*s) {
        char c = *s++;
        uint32_t d;
        if (c >= '0' && c <= '9') d = (uint32_t)(c - '0');
        else if (c >= 'a' && c <= 'f') d = (uint32_t)(c - 'a' + 10);
        else if (c >= 'A' && c <= 'F') d = (uint32_t)(c - 'A' + 10);
        else break;
        v = (v << 4) | d;
    }
    return v;
}

static void hexdump_bytes(const uint8_t *p, uint32_t n) {
    for (uint32_t i = 0; i < n; i += 16) {
        kprintf("%04x  ", i);
        for (uint32_t j = 0; j < 16; j++) {
            if (i + j < n) {
                kprintf("%02x ", p[i + j]);
            } else {
                kprintf("   ");
            }
        }
        kprintf(" |");
        for (uint32_t j = 0; j < 16 && i + j < n; j++) {
            char c = (char)p[i + j];
            vga_putchar((c >= 32 && c < 127) ? c : '.');
        }
        kprintf("|\n");
    }
}

static void run_line(char *line) {
    while (*line == ' ' || *line == '\t') {
        line++;
    }
    if (!*line) {
        return;
    }

    char cmd[32];
    int i = 0;
    while (line[i] && line[i] != ' ' && line[i] != '\t' && i < 31) {
        cmd[i] = line[i];
        i++;
    }
    cmd[i] = 0;
    const char *args = line + i;
    skip_ws(&args);

    if (strcmp(cmd, "help") == 0 || strcmp(cmd, "?") == 0) {
        cmd_help();
    } else if (strcmp(cmd, "about") == 0 || strcmp(cmd, "version") == 0) {
        cmd_about();
    } else if (strcmp(cmd, "logo") == 0) {
        shell_logo();
    } else if (strcmp(cmd, "clear") == 0 || strcmp(cmd, "cls") == 0) {
        vga_clear();
    } else if (strcmp(cmd, "echo") == 0) {
        kprintf("%s\n", args);
    } else if (strcmp(cmd, "uname") == 0) {
        kprintf("%s %s %s %s GNU/PROTON\n",
                PROTON_NAME, PROTON_VERSION, PROTON_ARCH, PROTON_CODENAME);
    } else if (strcmp(cmd, "date") == 0) {
        char buf[24];
        rtc_format(buf, sizeof(buf));
        kprintf("%s\n", buf);
    } else if (strcmp(cmd, "uptime") == 0) {
        uint32_t ms = pit_uptime_ms();
        kprintf("up %u.%03u seconds  (%u ticks)\n",
                ms / 1000, ms % 1000, pit_ticks());
    } else if (strcmp(cmd, "ticks") == 0) {
        kprintf("%u\n", pit_ticks());
    } else if (strcmp(cmd, "cpu") == 0) {
        cpu_info_print();
    } else if (strcmp(cmd, "mem") == 0 || strcmp(cmd, "free") == 0) {
        memory_dump_map();
        kprintf("total %u KiB  used %u KiB  free %u KiB\n",
                memory_total_kb(), memory_used_kb(), memory_free_kb());
    } else if (strcmp(cmd, "ls") == 0) {
        fs_list();
    } else if (strcmp(cmd, "cat") == 0) {
        fs_file_t *f = fs_find(args);
        if (!f) {
            kprintf("cat: %s: no such file\n", args);
        } else {
            for (uint32_t n = 0; n < f->size; n++) {
                vga_putchar(f->data[n]);
            }
            if (f->size == 0 || f->data[f->size - 1] != '\n') {
                vga_putchar('\n');
            }
        }
    } else if (strcmp(cmd, "write") == 0) {
        char name[FS_MAX_NAME];
        int n = 0;
        while (args[n] && args[n] != ' ' && n < FS_MAX_NAME - 1) {
            name[n] = args[n];
            n++;
        }
        name[n] = 0;
        const char *text = args + n;
        skip_ws(&text);
        if (!name[0]) {
            kprintf("usage: write NAME TEXT\n");
        } else if (fs_write(name, text, (uint32_t)strlen(text)) < 0) {
            kprintf("write failed (readonly or full)\n");
        } else {
            kprintf("wrote %s (%u bytes)\n", name, (uint32_t)strlen(text));
        }
    } else if (strcmp(cmd, "rm") == 0) {
        int r = fs_remove(args);
        if (r == -1) kprintf("rm: not found\n");
        else if (r == -3) kprintf("rm: readonly\n");
        else kprintf("removed %s\n", args);
    } else if (strcmp(cmd, "hexdump") == 0) {
        fs_file_t *f = fs_find(args);
        if (!f) kprintf("hexdump: not found\n");
        else hexdump_bytes((const uint8_t *)f->data, f->size);
    } else if (strcmp(cmd, "calc") == 0) {
        cmd_calc(args);
    } else if (strcmp(cmd, "peek") == 0) {
        uint32_t addr = parse_hex(args);
        if (addr < 0x1000) {
            kprintf("refusing to peek low memory\n");
        } else {
            uint32_t v = *(volatile uint32_t *)addr;
            kprintf("%p = 0x%08x\n", (void *)addr, v);
        }
    } else if (strcmp(cmd, "dmesg") == 0) {
        vga_disable_log(true);
        kprintf("---- dmesg ----\n");
        kprintf("%s", klog_buffer());
        kprintf("---- end ----\n");
        vga_disable_log(false);
    } else if (strcmp(cmd, "ps") == 0) {
        kprintf("  PID  STATE   NAME\n");
        kprintf("    0  run     idle/hlt\n");
        kprintf("    1  run     kmain/shell\n");
        kprintf("    2  irq     pit-100hz\n");
        kprintf("    3  irq     ps2-keyboard\n");
        kprintf("    4  irq     ps2-mouse\n");
    } else if (strcmp(cmd, "color") == 0) {
        int c = atoi(args);
        if (c < 0 || c > 15) c = COLOR_LIGHT_CYAN;
        user_color = vga_color(c, COLOR_BLACK);
        vga_set_color(user_color);
        kprintf("color set to %d\n", c);
    } else if (strcmp(cmd, "gui") == 0 || strcmp(cmd, "startx") == 0) {
        gui_run();
    } else if (strcmp(cmd, "snake") == 0) {
        snake_run();
    } else if (strcmp(cmd, "fortune") == 0) {
        cmd_fortune();
    } else if (strcmp(cmd, "cowsay") == 0) {
        cmd_cowsay(args);
    } else if (strcmp(cmd, "grub") == 0) {
        kprintf("Boot protocol : Multiboot 1 (magic 0x2BADB002)\n");
        kprintf("Loader        : %s\n", PROTON_BOOTLOADER);
        kprintf("Kernel file   : /boot/proton.bin  (ELF32, load 1 MiB)\n");
        kprintf("grub.cfg      : /boot/grub/grub.cfg\n");
        kprintf("menuentry     : \"PROTON 32-bit System\"\n");
        kprintf("To rebuild ISO with system GRUB:  make iso-grub\n");
    } else if (strcmp(cmd, "test") == 0) {
        kprintf("heap kmalloc... ");
        void *p = kmalloc(128);
        void *q = kmalloc(64);
        if (p && q) {
            memset(p, 0xAB, 128);
            kfree(q);
            kfree(p);
            kprintf("ok\n");
        } else {
            kprintf("FAIL\n");
        }
        kprintf("PIT ticks=%u  (should increase)\n", pit_ticks());
        pit_sleep(50);
        kprintf("after 50ms ticks=%u\n", pit_ticks());
        kprintf("string strlen(\"PROTON\")=%u\n", (uint32_t)strlen("PROTON"));
        kprintf("all tests done\n");
    } else if (strcmp(cmd, "sleep") == 0) {
        pit_sleep((uint32_t)atoi(args));
    } else if (strcmp(cmd, "reboot") == 0) {
        reboot();
    } else if (strcmp(cmd, "halt") == 0 || strcmp(cmd, "shutdown") == 0) {
        halt();
    } else if (strcmp(cmd, "whoami") == 0) {
        kprintf("root\n");
    } else {
        kprintf("%s: command not found. try 'help'\n", cmd);
    }
}

static void hist_add(const char *line) {
    if (!line[0]) {
        return;
    }
    int slot = hist_n % HIST_MAX;
    strncpy(hist[slot], line, LINE_MAX - 1);
    hist[slot][LINE_MAX - 1] = 0;
    hist_n++;
}

void shell_init(void) {
    user_color = vga_color(COLOR_LIGHT_GRAY, COLOR_BLACK);
    hist_n = 0;
    vga_set_color(user_color);
    kprintf("Type 'help', 'gui' for desktop, 'snake' to play.\n\n");
}

void shell_run(void) {
    char line[LINE_MAX];
    int hist_view = -1;

    for (;;) {
        char clock[24];
        rtc_format(clock, sizeof(clock));
        char right[40];
        /* build "ticks N | time" */
        strcpy(right, clock);
        vga_status("PROTON 32-bit  |  help  snake  about  grub", right);

        prompt();
        int len = 0;
        line[0] = 0;
        hist_view = -1;

        for (;;) {
            int k = keyboard_getchar();
            if (k == '\n') {
                vga_putchar('\n');
                break;
            }
            if (k == '\b') {
                if (len > 0) {
                    len--;
                    line[len] = 0;
                    vga_putchar('\b');
                }
                continue;
            }
            if (k == KEY_UP) {
                if (hist_n == 0) {
                    continue;
                }
                if (hist_view < 0) {
                    hist_view = hist_n - 1;
                } else if (hist_view > 0 && hist_n - hist_view < HIST_MAX) {
                    hist_view--;
                }
                while (len > 0) {
                    vga_putchar('\b');
                    len--;
                }
                strncpy(line, hist[hist_view % HIST_MAX], LINE_MAX - 1);
                len = (int)strlen(line);
                vga_write(line);
                continue;
            }
            if (k == KEY_DOWN) {
                while (len > 0) {
                    vga_putchar('\b');
                    len--;
                }
                line[0] = 0;
                hist_view = -1;
                continue;
            }
            if (k == KEY_F1) {
                vga_putchar('\n');
                cmd_help();
                prompt();
                continue;
            }
            if (k < 32 || k >= 127) {
                continue;
            }
            if (len < LINE_MAX - 1) {
                line[len++] = (char)k;
                line[len] = 0;
                vga_putchar((char)k);
            }
        }
        hist_add(line);
        vga_set_color(user_color);
        run_line(line);
    }
}
