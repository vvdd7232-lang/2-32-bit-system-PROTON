#include "cpu.h"
#include "vga.h"
#include "string.h"

static void cpuid(uint32_t leaf, uint32_t *a, uint32_t *b, uint32_t *c, uint32_t *d) {
    __asm__ volatile ("cpuid"
                      : "=a"(*a), "=b"(*b), "=c"(*c), "=d"(*d)
                      : "a"(leaf), "c"(0));
}

void cpu_vendor(char vendor[13]) {
    uint32_t a, b, c, d;
    cpuid(0, &a, &b, &c, &d);
    memcpy(vendor + 0, &b, 4);
    memcpy(vendor + 4, &d, 4);
    memcpy(vendor + 8, &c, 4);
    vendor[12] = 0;
}

void cpu_brand(char brand[49]) {
    uint32_t a, b, c, d;
    memset(brand, 0, 49);
    cpuid(0x80000000u, &a, &b, &c, &d);
    if (a < 0x80000004u) {
        strcpy(brand, "unknown");
        return;
    }
    for (uint32_t i = 0; i < 3; i++) {
        cpuid(0x80000002u + i, &a, &b, &c, &d);
        memcpy(brand + i * 16 + 0, &a, 4);
        memcpy(brand + i * 16 + 4, &b, 4);
        memcpy(brand + i * 16 + 8, &c, 4);
        memcpy(brand + i * 16 + 12, &d, 4);
    }
    brand[48] = 0;
}

void cpu_info_print(void) {
    char vendor[13];
    char brand[49];
    uint32_t a, b, c, d;
    cpu_vendor(vendor);
    cpu_brand(brand);
    cpuid(1, &a, &b, &c, &d);
    kprintf("CPU vendor : %s\n", vendor);
    kprintf("CPU brand  : %s\n", brand);
    kprintf("family=%u model=%u stepping=%u\n",
            (a >> 8) & 0xF, (a >> 4) & 0xF, a & 0xF);
    kprintf("features   :");
    if (d & (1u << 4))  kprintf(" TSC");
    if (d & (1u << 5))  kprintf(" MSR");
    if (d & (1u << 15)) kprintf(" CMOV");
    if (d & (1u << 23)) kprintf(" MMX");
    if (d & (1u << 25)) kprintf(" SSE");
    if (d & (1u << 26)) kprintf(" SSE2");
    if (c & (1u << 0))  kprintf(" SSE3");
    if (c & (1u << 31)) kprintf(" HYPERVISOR");
    kprintf("\nmode       : 32-bit protected (ring 0)\n");
}
