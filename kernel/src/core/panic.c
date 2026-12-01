#include "panic.h"
#include "log.h"
#include "../graphics/gfx.h"

static void centered_text(int y,
                          const char *text,
                          int scale,
                          uint32_t color)
{
    int x = ((int)gfx_width()
             - gfx_text_width(text, scale)) / 2;

    gfx_text(x, y, text, scale, color);
}

noreturn void kernel_halt(void)
{
    asm volatile("cli" ::: "memory");

    for (;;) {
        asm volatile("hlt" ::: "memory");
    }
}

noreturn void kernel_panic(const char *reason)
{
    asm volatile("cli" ::: "memory");

    log_write(LOG_FATAL, "Kernel", reason);
    log_write(LOG_FATAL, "Kernel", "System halted");

    if (gfx_width() && gfx_height()) {
        int cx = gfx_width() / 2;
        int cy = gfx_height() / 2;

        gfx_gradient(
            RGB(24, 18, 32),
            RGB(43, 26, 44)
        );

        /* Error symbol. */
        gfx_rect(cx - 3, cy - 150,
                 6, 48, RGB(255, 145, 163));

        gfx_rect(cx - 3, cy - 92,
                 6, 6, RGB(255, 145, 163));

        centered_text(
            cy - 45,
            "VESALUNEOS NEEDS TO RESTART",
            3,
            RGB(243, 245, 255)
        );

        centered_text(
            cy + 5,
            "AN UNEXPECTED ERROR OCCURRED",
            2,
            RGB(190, 173, 198)
        );

        centered_text(
            cy + 50,
            "PLEASE RESTART YOUR COMPUTER",
            2,
            RGB(190, 173, 198)
        );

        centered_text(
            gfx_height() - 42,
            "KERNEL PANIC - GENESIS",
            2,
            RGB(145, 125, 155)
        );
    }

    kernel_halt();
}
