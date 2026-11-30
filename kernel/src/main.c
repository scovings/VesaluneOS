#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdnoreturn.h>
#include <limine.h>

#include "graphics/gfx.h"

/* Limine boot protocol. */

__attribute__((used, section(".limine_requests")))
static volatile uint64_t limine_base_revision[] =
    LIMINE_BASE_REVISION(6);

__attribute__((used, section(".limine_requests")))
static volatile struct limine_framebuffer_request
framebuffer_request = {
    .id = LIMINE_FRAMEBUFFER_REQUEST_ID,
    .revision = 0
};

__attribute__((used, section(".limine_requests_start")))
static volatile uint64_t limine_requests_start_marker[] =
    LIMINE_REQUESTS_START_MARKER;

__attribute__((used, section(".limine_requests_end")))
static volatile uint64_t limine_requests_end_marker[] =
    LIMINE_REQUESTS_END_MARKER;

static noreturn void halt(void)
{
    asm volatile("cli");

    for (;;)
        asm volatile("hlt" ::: "memory");
}

static void centered_text(int y, const char *text,
                          int scale, uint32_t color)
{
    int x = ((int)gfx_width()
             - gfx_text_width(text, scale)) / 2;

    gfx_text(x, y, text, scale, color);
}

static void draw_logo(int cx, int cy)
{
    /* Vela's signature V-shaped emblem. */

    for (int y = 0; y < 100; y++) {
        int offset = (100 - y) * 48 / 100;
        int thickness = 14;

        uint32_t color = RGB(
            146 - y / 15,
            217 - y * 86 / 100,
            255
        );

        gfx_rect(cx - offset - thickness / 2,
                 cy + y, thickness, 1, color);

        gfx_rect(cx + offset - thickness / 2,
                 cy + y, thickness, 1, color);
    }

    /* Small star above the emblem. */

    for (int y = -8; y <= 8; y++) {
        int half = 8 - (y < 0 ? -y : y);

        gfx_rect(cx - half, cy - 20 + y,
                 half * 2 + 1, 1,
                 RGB(243, 245, 255));
    }
}

static void vela_splash(void)
{
    int cx = gfx_width() / 2;
    int cy = gfx_height() / 2;

    gfx_gradient(
        RGB(10, 15, 29),
        RGB(30, 39, 66)
    );

    draw_logo(cx, cy - 150);

    centered_text(cy - 12, "VELAOS", 5,
                  RGB(243, 245, 255));

    centered_text(cy + 48, "SIMPLY EVERYTHING", 2,
                  RGB(155, 169, 198));

    /* Completed graphics initialization indicator. */

    gfx_rect(cx - 100, cy + 100,
             200, 4, RGB(152, 149, 255));

    centered_text(cy + 122, "KERNEL READY", 2,
                  RGB(155, 169, 198));

    centered_text(gfx_height() - 42,
                  "GENESIS - V0.0.1 DEV", 2,
                  RGB(112, 127, 158));
}

void kmain(void)
{
    if (!LIMINE_BASE_REVISION_SUPPORTED(
            limine_base_revision))
        halt();

    if (framebuffer_request.response == NULL ||
        framebuffer_request.response->framebuffer_count < 1)
        halt();

    struct limine_framebuffer *fb =
        framebuffer_request.response->framebuffers[0];

    if (!gfx_init(fb))
        halt();

    vela_splash();

    halt();
}
