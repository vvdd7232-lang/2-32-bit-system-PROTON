#ifndef PIT_H
#define PIT_H

#include <stdint.h>

void     pit_init(uint32_t hz);
uint32_t pit_ticks(void);
uint32_t pit_uptime_ms(void);
void     pit_sleep(uint32_t ms);

#endif
