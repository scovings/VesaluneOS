#ifndef VESA_PIT_H
#define VESA_PIT_H

#include <stdint.h>
#include <stdbool.h>

#define PIT_FREQUENCY 100

bool pit_init(void);

uint64_t pit_ticks(void);
uint64_t pit_uptime_ms(void);

#endif
