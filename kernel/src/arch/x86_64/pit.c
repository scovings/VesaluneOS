#include "pit.h"
#include "pic.h"
#include "idt.h"
#include "io.h"

#include "../../core/log.h"

#define PIT_COMMAND 0x43
#define PIT_CHANNEL0 0x40
#define PIT_BASE_FREQUENCY 1193182ULL

volatile uint64_t vesa_timer_ticks
    __attribute__((aligned(8)));

extern void pit_irq_entry(void);

/*
 * Minimal timer interrupt handler.
 *
 * Preserve RAX, increment the tick counter,
 * acknowledge the PIC and return to the
 * interrupted kernel code.
 */

__asm__(
    ".text\n"
    ".global pit_irq_entry\n"
    ".type pit_irq_entry, @function\n"

    "pit_irq_entry:\n"
    "    pushq %rax\n"
    "    incq vesa_timer_ticks(%rip)\n"

    /* End of interrupt for IRQ0. */

    "    movb $0x20, %al\n"
    "    outb %al, $0x20\n"

    "    popq %rax\n"
    "    iretq\n"

    ".size pit_irq_entry, .-pit_irq_entry\n"
);

bool pit_init(void)
{
    vesa_timer_ticks = 0;

    if (!idt_register_irq(32, pit_irq_entry))
        return false;

    uint16_t divisor =
        PIT_BASE_FREQUENCY / PIT_FREQUENCY;

    /* Channel 0, low/high byte, rate generator. */

    outb(PIT_COMMAND, 0x34);

    outb(PIT_CHANNEL0, divisor & 0xFF);
    outb(PIT_CHANNEL0, divisor >> 8);

    /* Enable timer interrupts only. */

    pic_unmask(0);

    log_write(LOG_INFO, "PIT",
              "System timer initialized at nominal 100 Hz");

    return true;
}

uint64_t pit_ticks(void)
{
    return vesa_timer_ticks;
}

uint64_t pit_uptime_ms(void)
{
    return pit_ticks() * 1000 / PIT_FREQUENCY;
}
