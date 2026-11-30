#ifndef VELA_SERIAL_H
#define VELA_SERIAL_H

#include <stdbool.h>

bool serial_init(void);
void serial_putchar(char c);
void serial_write(const char *text);

#endif
