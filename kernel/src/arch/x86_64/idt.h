#ifndef VELA_IDT_H
#define VELA_IDT_H

#include <stdbool.h>

void idt_init(void);
bool idt_verify(void);

#endif
