#ifndef VELA_IDT_H
#define VELA_IDT_H

#include <stdbool.h>
#include <stdint.h>

void idt_init(void);
bool idt_verify(void);

bool idt_register_irq(
    uint8_t vector,
    void (*handler)(void)
);

#endif
