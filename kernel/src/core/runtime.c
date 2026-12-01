#include "runtime.h"
#include "log.h"

#include "../arch/x86_64/pit.h"
#include "../arch/x86_64/serial.h"
#include "../graphics/gfx.h"

static void number_to_string(
    uint64_t value,
    char *output)
{
    char reverse[21];
    unsigned int length = 0;

    do {
        reverse[length++] = '0' + value % 10;
        value /= 10;
    } while (value);

    unsigned int i = 0;

    while (length)
        output[i++] = reverse[--length];

    output[i] = '\0';
}

static void draw_uptime(uint64_t seconds)
{
    char number[21];

    number_to_string(seconds, number);

    int cx = gfx_width() / 2;
    int y = gfx_height() / 2 + 165;

    gfx_rect(cx - 180, y - 5,
             360, 35, RGB(23, 30, 51));

    gfx_text(cx - 160, y,
             "UPTIME", 2, RGB(155, 169, 198));

    gfx_text(cx - 35, y,
             number, 2, RGB(146, 217, 255));

    gfx_text(cx + 110, y,
             "SEC", 2, RGB(155, 169, 198));
}

noreturn void runtime_start(void)
{
    uint64_t last_second = UINT64_MAX;

    log_write(LOG_INFO, "Runtime",
              "Entering kernel runtime");

    log_write(LOG_INFO, "Runtime",
              "Hardware interrupts enabled");

    asm volatile("sti" ::: "memory");

    for (;;) {
        uint64_t seconds =
            pit_ticks() / PIT_FREQUENCY;

        if (seconds != last_second) {
            last_second = seconds;

            draw_uptime(seconds);

            if (seconds == 1) {
                log_write(LOG_INFO, "PIT",
                          "First 100 timer ticks received");
            }

            if (seconds % 10 == 0 && seconds != 0) {
                char number[21];

                number_to_string(seconds, number);

                serial_write("[TIME ] Uptime: ");
                serial_write(number);
                serial_write(" seconds\n");
            }
        }

        /*
         * Sleep until the next hardware interrupt.
         * Avoid consuming CPU time unnecessarily.
         */

        asm volatile("hlt" ::: "memory");
    }
}
