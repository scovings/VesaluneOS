#include "serial.h"
#include "io.h"

#define COM1 0x3F8
#define SERIAL_TIMEOUT 100000

static bool initialized = false;

bool serial_init(void)
{
    initialized = false;

    /* Disable UART interrupts. */
    outb(COM1 + 1, 0x00);

    /* Enable divisor latch. */
    outb(COM1 + 3, 0x80);

    /* Set baud rate to 115200. */
    outb(COM1 + 0, 0x01);
    outb(COM1 + 1, 0x00);

    /* Eight data bits, no parity, one stop bit. */
    outb(COM1 + 3, 0x03);

    /* Enable and clear FIFO buffers. */
    outb(COM1 + 2, 0xC7);

    /* Enable loopback mode for testing. */
    outb(COM1 + 4, 0x1E);
    outb(COM1 + 0, 0xAE);

    bool detected = false;

    for (unsigned int i = 0; i < SERIAL_TIMEOUT; i++) {
        if (inb(COM1 + 5) & 0x01) {
            detected = inb(COM1 + 0) == 0xAE;
            break;
        }
    }

    /* Restore normal operation. */
    outb(COM1 + 4, 0x0F);

    initialized = detected;

    return initialized;
}

void serial_putchar(char c)
{
    if (!initialized)
        return;

    for (unsigned int i = 0; i < SERIAL_TIMEOUT; i++) {
        if (inb(COM1 + 5) & 0x20) {
            outb(COM1, (unsigned char)c);
            return;
        }
    }
}

void serial_write(const char *text)
{
    if (!text)
        return;

    while (*text) {
        if (*text == '\n')
            serial_putchar('\r');

        serial_putchar(*text++);
    }
}
