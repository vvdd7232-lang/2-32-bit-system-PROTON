#include "keyboard.h"
#include "idt.h"
#include "ports.h"

#define KBD_BUF 256

static volatile uint8_t buf[KBD_BUF];
static volatile uint32_t head, tail;
static volatile bool shift, caps, ext;

static const char map[128] = {
    0, 27, '1', '2', '3', '4', '5', '6', '7', '8', '9', '0', '-', '=', '\b',
    '\t', 'q', 'w', 'e', 'r', 't', 'y', 'u', 'i', 'o', 'p', '[', ']', '\n', 0,
    'a', 's', 'd', 'f', 'g', 'h', 'j', 'k', 'l', ';', '\'', '`', 0, '\\',
    'z', 'x', 'c', 'v', 'b', 'n', 'm', ',', '.', '/', 0, '*', 0, ' ', 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    '-', 0, 0, 0, '+', 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
};

static const char map_shift[128] = {
    0, 27, '!', '@', '#', '$', '%', '^', '&', '*', '(', ')', '_', '+', '\b',
    '\t', 'Q', 'W', 'E', 'R', 'T', 'Y', 'U', 'I', 'O', 'P', '{', '}', '\n', 0,
    'A', 'S', 'D', 'F', 'G', 'H', 'J', 'K', 'L', ':', '"', '~', 0, '|',
    'Z', 'X', 'C', 'V', 'B', 'N', 'M', '<', '>', '?', 0, '*', 0, ' ', 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    '-', 0, 0, 0, '+', 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
};

static void push(uint8_t c) {
    uint32_t n = (head + 1) % KBD_BUF;
    if (n != tail) {
        buf[head] = c;
        head = n;
    }
}

static void handle_scancode(uint8_t sc) {
    if (sc == 0xE0) {
        ext = true;
        return;
    }

    if (ext) {
        ext = false;
        if (sc & 0x80) {
            return;
        }
        switch (sc) {
        case 0x48: push(KEY_UP); break;
        case 0x50: push(KEY_DOWN); break;
        case 0x4B: push(KEY_LEFT); break;
        case 0x4D: push(KEY_RIGHT); break;
        case 0x47: push(KEY_HOME); break;
        case 0x4F: push(KEY_END); break;
        case 0x53: push(KEY_DELETE); break;
        default: break;
        }
        return;
    }

    if (sc == 0x2A || sc == 0x36) {
        shift = true;
        return;
    }
    if (sc == 0xAA || sc == 0xB6) {
        shift = false;
        return;
    }
    if (sc == 0x3A) {
        caps = !caps;
        return;
    }
    if (sc & 0x80) {
        return;
    }

    if (sc == 0x3B) {
        push(KEY_F1);
        return;
    }

    char c = shift ? map_shift[sc] : map[sc];
    if (!c) {
        return;
    }
    if (caps && c >= 'a' && c <= 'z') {
        c = (char)(c - 32);
    } else if (caps && c >= 'A' && c <= 'Z' && !shift) {
        c = (char)(c + 32);
    }
    push((uint8_t)c);
}

static void keyboard_callback(registers_t *regs) {
    (void)regs;
    uint8_t st = inb(0x64);
    if ((st & 0x21) != 0x01) {
        return; /* empty or AUX (mouse) */
    }
    handle_scancode(inb(0x60));
}

void keyboard_init(void) {
    head = tail = 0;
    shift = caps = ext = false;
    irq_install_handler(1, keyboard_callback);
}

int keyboard_poll(void) {
    if (head != tail) {
        uint8_t c = buf[tail];
        tail = (tail + 1) % KBD_BUF;
        return (int)c;
    }
    /* Hardware poll: keyboard only, never consume mouse (AUX) bytes. */
    uint8_t st = inb(0x64);
    if ((st & 0x21) == 0x01) {
        handle_scancode(inb(0x60));
        if (head != tail) {
            uint8_t c = buf[tail];
            tail = (tail + 1) % KBD_BUF;
            return (int)c;
        }
    }
    return -1;
}

int keyboard_getchar(void) {
    int c;
    while ((c = keyboard_poll()) < 0) {
        cpu_halt();
    }
    return c;
}

bool keyboard_shift(void) {
    return shift;
}

void keyboard_flush(void) {
    head = tail = 0;
}
