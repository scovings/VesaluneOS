#ifndef VELA_GDT_H
#define VELA_GDT_H

#include <stdbool.h>

#define GDT_KERNEL_CODE 0x08
#define GDT_KERNEL_DATA 0x10

void gdt_init(void);
bool gdt_verify(void);

#endif
