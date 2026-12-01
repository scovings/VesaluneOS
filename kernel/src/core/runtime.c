#include "runtime.h"
#include "log.h"
#include "panic.h"

#include "../arch/x86_64/pit.h"
#include "../arch/x86_64/serial.h"
#include "../arch/x86_64/keyboard.h"

#include "../console/console.h"
#include "../graphics/gfx.h"
#include "../shell/shell.h"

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

noreturn void runtime_start(bool serial_ok)
{
    uint64_t last_second = UINT64_MAX;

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

    if (!serial_ok) {
        console_set_color(RGB(255, 190, 120), RGB(13, 18, 32));
        console_writeln("Warning: COM1 serial unavailable.");
        console_reset_color();
    }

    shell_init();

    log_write(
        LOG_INFO,
        "Shell",
        "VesaShell initialized"
    );

    asm volatile("sti" ::: "memory");

    log_write(
        LOG_INFO,
        "Runtime",
        "Hardware interrupts enabled"
    );

    for (;;) {

        uint64_t seconds =
            pit_ticks() / PIT_FREQUENCY;

        if (seconds != last_second) {

            last_second = seconds;

            if (seconds != 0 &&
                seconds % 10 == 0) {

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
            shell_handle_char(character);
        }

        asm volatile("hlt" ::: "memory");
    }
}