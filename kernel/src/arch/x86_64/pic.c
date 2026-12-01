#include "pic.h"
#include "io.h"
#include "../../core/log.h"

#define PIC1_COMMAND 0x20
#define PIC1_DATA    0x21

#define PIC2_COMMAND 0xA0
#define PIC2_DATA    0xA1

#define PIC_EOI 0x20

void pic_init(void)
{
    /* Mask all hardware interrupts. */

    outb(PIC1_DATA, 0xFF);
    outb(PIC2_DATA, 0xFF);

    /* Begin initialization. */

    outb(PIC1_COMMAND, 0x11);
    io_wait();

    outb(PIC2_COMMAND, 0x11);
    io_wait();

    /* Remap IRQs to vectors 32-47. */

    outb(PIC1_DATA, 0x20);
    io_wait();

    outb(PIC2_DATA, 0x28);
    io_wait();

    /* Configure the cascade connection. */

    outb(PIC1_DATA, 0x04);
    io_wait();

    outb(PIC2_DATA, 0x02);
    io_wait();

    /* Select 8086 mode. */

    outb(PIC1_DATA, 0x01);
    io_wait();

    outb(PIC2_DATA, 0x01);
    io_wait();

    /* Keep everything masked initially. */

    outb(PIC1_DATA, 0xFF);
    outb(PIC2_DATA, 0xFF);

    log_write(LOG_INFO, "PIC",
              "Interrupt controller initialized");

    log_write(LOG_INFO, "PIC",
              "Hardware IRQs remapped to vectors 32-47");
}

void pic_mask(uint8_t irq)
{
    if (irq >= 16)
        return;

    uint16_t port;

    if (irq < 8) {
        port = PIC1_DATA;
    } else {
        port = PIC2_DATA;
        irq -= 8;
    }

    outb(port, inb(port) | (1U << irq));
}

void pic_unmask(uint8_t irq)
{
    if (irq >= 16)
        return;

    uint16_t port;

    if (irq < 8) {
        port = PIC1_DATA;
    } else {
        port = PIC2_DATA;
        irq -= 8;
    }

    outb(port, inb(port) & ~(1U << irq));

    if (port == PIC2_DATA) {
        outb(PIC1_DATA,
             inb(PIC1_DATA) & ~(1U << 2));
    }
}

void pic_eoi(uint8_t irq)
{
    if (irq >= 16)
        return;

    if (irq >= 8)
        outb(PIC2_COMMAND, PIC_EOI);

    outb(PIC1_COMMAND, PIC_EOI);
}
