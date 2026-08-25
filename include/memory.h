#ifndef MEMORY_H
#define MEMORY_H

#include "proton.h"
#include "multiboot.h"

void     memory_init(multiboot_info_t *mbi);
void    *kmalloc(size_t size);
void     kfree(void *ptr);
uint32_t memory_total_kb(void);
uint32_t memory_used_kb(void);
uint32_t memory_free_kb(void);
void     memory_dump_map(void);

#endif
