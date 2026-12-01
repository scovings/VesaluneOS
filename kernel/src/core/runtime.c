#include "runtime.h"
#include "log.h"
#include "panic.h"

#include "../arch/x86_64/pit.h"
#include "../arch/x86_64/serial.h"
#include "../arch/x86_64/keyboard.h"

#include "../graphics/gfx.h"
#include "../console/console.h"

static void number_to_string(
    uint64_t value,
    char *output)
{
    char reverse[21];
    unsigned int length = 0;

    do {
        reverse[length++] =
            '0' + value % 10;

        value /= 10;

    } while (value);

    unsigned int i = 0;

    while (length)
        output[i++] = reverse[--length];

    output[i] = '\0';
}

static void console_welcome(void)
{
    console_set_color(
        RGB(146, 217, 255),
        RGB(13, 18, 32)
    );

    console_writeln(
        "VelaOS Genesis v0.0.8-dev"
    );

    console_reset_color();

    console_writeln(
        "Vela Core initialized successfully."
    );

    console_putchar('\n');

    console_set_color(
        RGB(138, 214, 174),
        RGB(13, 18, 32)
    );

    console_writeln("Console ready.");

    console_reset_color();

    console_writeln(
        "Keyboard input is enabled."
    );

    console_putchar('\n');

    console_writeln(
        "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
    );

    console_writeln(
        "abcdefghijklmnopqrstuvwxyz"
    );

    console_writeln(
        "0123456789 !@#$%&*()-_=+"
    );

    console_putchar('\n');
}

noreturn void runtime_start(void)
{
    uint64_t last_second = UINT64_MAX;

    unsigned int input_length = 0;

    log_write(
        LOG_INFO,
        "Runtime",
        "Entering kernel runtime"
    );

    if (!console_init()) {
        kernel_panic(
            "Console initialization failed"
        );
    }

    log_write(
        LOG_INFO,
        "Console",
        "Framebuffer console initialized"
    );

    console_welcome();

    log_write(
        LOG_INFO,
        "Runtime",
        "Hardware interrupts enabled"
    );

    asm volatile("sti" ::: "memory");

    for (;;) {

        uint64_t seconds =
            pit_ticks() / PIT_FREQUENCY;

        if (seconds != last_second) {

            last_second = seconds;

            if (seconds % 10 == 0 &&
                seconds != 0) {

                char number[21];

                number_to_string(
                    seconds, number
                );

                serial_write("[TIME ] Uptime: ");
                serial_write(number);
                serial_write(" seconds\n");
            }
        }

        char character;

        while (keyboard_read_char(&character)) {

            if (character == '\b') {

                if (input_length > 0) {
                    console_putchar('\b');
                    input_length--;
                }

            } else if (character == '\n') {

                console_putchar('\n');
                input_length = 0;

            } else if (character >= 32 &&
                       character <= 126) {

                console_putchar(character);
                input_length++;
            }
        }

        asm volatile("hlt" ::: "memory");
    }
}