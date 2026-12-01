#ifndef VELA_CONSOLE_H
#define VELA_CONSOLE_H

#include <stdint.h>
#include <stdbool.h>

bool console_init(void);

void console_clear(void);

void console_putchar(char character);
void console_write(const char *text);
void console_writeln(const char *text);

void console_set_color(
    uint32_t foreground,
    uint32_t background
);

void console_reset_color(void);

void console_cursor_visible(bool visible);

unsigned int console_columns(void);
unsigned int console_rows(void);

#endif