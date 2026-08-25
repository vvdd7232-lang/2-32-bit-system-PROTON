#include "memory.h"
#include "vga.h"
#include "string.h"

extern uint32_t _kernel_end;

#define HEAP_MARK  0x50524F54u /* 'PROT' */
#define ALIGN_UP(x, a) (((x) + ((a) - 1)) & ~((a) - 1))

typedef struct block {
    uint32_t magic;
    uint32_t size;
    uint32_t used;
    struct block *next;
} block_t;

static block_t *heap;
static uint32_t heap_start;
static uint32_t heap_end;
static uint32_t total_kb;
static uint32_t mmap_count;
static multiboot_mmap_entry_t mmap_copy[16];

void memory_init(multiboot_info_t *mbi) {
    total_kb = 32 * 1024;
    mmap_count = 0;

    if (mbi && (mbi->flags & MULTIBOOT_INFO_MEMORY)) {
        total_kb = mbi->mem_lower + mbi->mem_upper;
    }

    if (mbi && (mbi->flags & MULTIBOOT_INFO_MMAP) && mbi->mmap_length) {
        uint32_t off = 0;
        while (off < mbi->mmap_length && mmap_count < 16) {
            multiboot_mmap_entry_t *e =
                (multiboot_mmap_entry_t *)(mbi->mmap_addr + off);
            mmap_copy[mmap_count++] = *e;
            off += e->size + sizeof(e->size);
        }
    }

    heap_start = ALIGN_UP((uint32_t)&_kernel_end, 16);
    /* Use memory above 1 MiB reported by GRUB, leave a safety margin. */
    uint32_t upper_bytes = 16u * 1024u * 1024u;
    if (mbi && (mbi->flags & MULTIBOOT_INFO_MEMORY) && mbi->mem_upper > 1024) {
        /* mem_upper is KB above 1 MiB */
        if (mbi->mem_upper > 4 * 1024) {
            upper_bytes = (mbi->mem_upper - 256) * 1024u;
        }
    }
    heap_end = 0x100000u + upper_bytes;
    if (heap_end > 0x08000000u) {
        heap_end = 0x08000000u; /* cap at 128 MiB */
    }
    if (heap_end <= heap_start + 4096) {
        heap_end = heap_start + 1024u * 1024u;
    }

    heap = (block_t *)heap_start;
    heap->magic = HEAP_MARK;
    heap->size  = heap_end - heap_start - sizeof(block_t);
    heap->used  = 0;
    heap->next  = 0;
}

void *kmalloc(size_t size) {
    if (size == 0) {
        return 0;
    }
    size = ALIGN_UP(size, 8);
    block_t *b = heap;
    while (b) {
        if (b->magic != HEAP_MARK) {
            return 0;
        }
        if (!b->used && b->size >= size) {
            if (b->size >= size + sizeof(block_t) + 16) {
                block_t *n = (block_t *)((uint8_t *)b + sizeof(block_t) + size);
                n->magic = HEAP_MARK;
                n->size  = b->size - size - sizeof(block_t);
                n->used  = 0;
                n->next  = b->next;
                b->next  = n;
                b->size  = (uint32_t)size;
            }
            b->used = 1;
            return (void *)(b + 1);
        }
        b = b->next;
    }
    return 0;
}

void kfree(void *ptr) {
    if (!ptr) {
        return;
    }
    block_t *b = ((block_t *)ptr) - 1;
    if (b->magic != HEAP_MARK) {
        return;
    }
    b->used = 0;
    /* simple coalescing with next */
    if (b->next && !b->next->used &&
        (uint8_t *)b + sizeof(block_t) + b->size == (uint8_t *)b->next) {
        b->size += sizeof(block_t) + b->next->size;
        b->next  = b->next->next;
    }
}

uint32_t memory_total_kb(void) {
    return total_kb;
}

uint32_t memory_used_kb(void) {
    uint32_t used = 0;
    block_t *b = heap;
    while (b) {
        if (b->used) {
            used += b->size + sizeof(block_t);
        }
        b = b->next;
    }
    used += heap_start - 0x100000u; /* kernel image */
    return used / 1024;
}

uint32_t memory_free_kb(void) {
    uint32_t t = memory_total_kb();
    uint32_t u = memory_used_kb();
    return t > u ? t - u : 0;
}

void memory_dump_map(void) {
    kprintf("Memory map (%u entries), total %u KiB\n", mmap_count, total_kb);
    kprintf("  heap %p .. %p\n", (void *)heap_start, (void *)heap_end);
    for (uint32_t i = 0; i < mmap_count; i++) {
        kprintf("  %p + %p  type=%u\n",
                (void *)mmap_copy[i].addr_low,
                (void *)mmap_copy[i].len_low,
                mmap_copy[i].type);
    }
    if (mmap_count == 0) {
        kprintf("  (no E820 map from bootloader - using GRUB mem_upper)\n");
    }
}
