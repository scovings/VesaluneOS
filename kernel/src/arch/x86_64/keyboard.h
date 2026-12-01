#ifndef VELA_KEYBOARD_H
#define VELA_KEYBOARD_H

#include <stdint.h>
#include <stdbool.h>

bool keyboard_init(void);

bool keyboard_read_char(char *character);

uint64_t keyboard_dropped_events(void);

#endif