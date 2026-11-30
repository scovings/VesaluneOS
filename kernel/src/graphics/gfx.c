#include "gfx.h"

static struct limine_framebuffer *screen;
static volatile uint32_t *pixels;
static uint32_t width;
static uint32_t height;
static uint64_t stride;

/* Initial 5x7 bitmap font: A-Z and 0-9. */
static const uint8_t font[36][7] = {
    {14,17,17,31,17,17,17}, /* A */
    {30,17,17,30,17,17,30}, /* B */
    {14,17,16,16,16,17,14}, /* C */
    {30,17,17,17,17,17,30}, /* D */
    {31,16,16,30,16,16,31}, /* E */
    {31,16,16,30,16,16,16}, /* F */
    {14,17,16,23,17,17,15}, /* G */
    {17,17,17,31,17,17,17}, /* H */
    {14,4,4,4,4,4,14},     /* I */
    {7,2,2,2,18,18,12},    /* J */
    {17,18,20,24,20,18,17}, /* K */
    {16,16,16,16,16,16,31}, /* L */
    {17,27,21,21,17,17,17}, /* M */
    {17,25,21,19,17,17,17}, /* N */
    {14,17,17,17,17,17,14}, /* O */
    {30,17,17,30,16,16,16}, /* P */
    {14,17,17,17,21,18,13}, /* Q */
    {30,17,17,30,20,18,17}, /* R */
    {15,16,16,14,1,1,30},  /* S */
    {31,4,4,4,4,4,4},      /* T */
    {17,17,17,17,17,17,14}, /* U */
    {17,17,17,17,17,10,4},  /* V */
    {17,17,17,21,21,21,10}, /* W */
    {17,17,10,4,10,17,17},  /* X */
    {17,17,10,4,4,4,4},    /* Y */
    {31,1,2,4,8,16,31},    /* Z */

    {14,17,19,21,25,17,14}, /* 0 */
    {4,12,4,4,4,4,14},     /* 1 */
    {14,17,1,2,4,8,31},    /* 2 */
    {30,1,1,14,1,1,30},    /* 3 */
    {2,6,10,18,31,2,2},    /* 4 */
    {31,16,16,30,1,1,30},  /* 5 */
    {14,16,16,30,17,17,14}, /* 6 */
    {31,1,2,4,8,8,8},      /* 7 */
    {14,17,17,14,17,17,14}, /* 8 */
    {14,17,17,15,1,1,14}   /* 9 */
};

static uint32_t channel(uint8_t value,
                        uint8_t size,
                        uint8_t shift)
{
    uint64_t max = ((uint64_t)1 << size) - 1;
    return (uint32_t)((value * max / 255) << shift);
}

static uint32_t encode(uint32_t color)
{
    return channel((color >> 16) & 255,
                   screen->red_mask_size,
                   screen->red_mask_shift)
         | channel((color >> 8) & 255,
                   screen->green_mask_size,
                   screen->green_mask_shift)
         | channel(color & 255,
                   screen->blue_mask_size,
                   screen->blue_mask_shift);
}

bool gfx_init(struct limine_framebuffer *fb)
{
    if (!fb || !fb->address ||
        fb->bpp != 32 ||
        fb->memory_model != LIMINE_FRAMEBUFFER_RGB ||
        !fb->width || !fb->height)
        return false;

    screen = fb;
    pixels = fb->address;
    width = fb->width;
    height = fb->height;
    stride = fb->pitch / 4;

    return true;
}

uint32_t gfx_width(void)
{
    return width;
}

uint32_t gfx_height(void)
{
    return height;
}

void gfx_pixel(int x, int y, uint32_t color)
{
    if (x < 0 || y < 0 ||
        (uint32_t)x >= width ||
        (uint32_t)y >= height)
        return;

    pixels[(uint64_t)y * stride + x] = encode(color);
}

void gfx_rect(int x, int y, int w, int h,
              uint32_t color)
{
    if (w <= 0 || h <= 0)
        return;

    int x0 = x < 0 ? 0 : x;
    int y0 = y < 0 ? 0 : y;
    int x1 = x + w;
    int y1 = y + h;

    if (x1 > (int)width)
        x1 = width;

    if (y1 > (int)height)
        y1 = height;

    uint32_t pixel = encode(color);

    for (int py = y0; py < y1; py++)
        for (int px = x0; px < x1; px++)
            pixels[(uint64_t)py * stride + px] = pixel;
}

void gfx_clear(uint32_t color)
{
    gfx_rect(0, 0, width, height, color);
}

static uint8_t mix(int a, int b, uint32_t t)
{
    return (uint8_t)((a * (255 - t) + b * t) / 255);
}

void gfx_gradient(uint32_t top, uint32_t bottom)
{
    for (uint32_t y = 0; y < height; y++) {
        uint32_t t = height > 1
            ? (uint64_t)y * 255 / (height - 1)
            : 0;

        uint32_t color = RGB(
            mix((top >> 16) & 255,
                (bottom >> 16) & 255, t),
            mix((top >> 8) & 255,
                (bottom >> 8) & 255, t),
            mix(top & 255, bottom & 255, t)
        );

        gfx_rect(0, y, width, 1, color);
    }
}

static void draw_char(int x, int y, char c,
                      int scale, uint32_t color)
{
    if (c >= 'a' && c <= 'z')
        c -= 'a' - 'A';

    int index = -1;

    if (c >= 'A' && c <= 'Z')
        index = c - 'A';
    else if (c >= '0' && c <= '9')
        index = 26 + c - '0';

    if (c == '.') {
        gfx_rect(x + 2 * scale, y + 6 * scale,
                 scale, scale, color);
        return;
    }

    if (c == '-') {
        gfx_rect(x + scale, y + 3 * scale,
                 3 * scale, scale, color);
        return;
    }

    if (index < 0)
        return;

    for (int row = 0; row < 7; row++) {
        for (int col = 0; col < 5; col++) {
            if (font[index][row] & (1 << (4 - col))) {
                gfx_rect(x + col * scale,
                         y + row * scale,
                         scale, scale, color);
            }
        }
    }
}

void gfx_text(int x, int y, const char *text,
              int scale, uint32_t color)
{
    if (scale <= 0)
        return;

    while (*text) {
        draw_char(x, y, *text, scale, color);
        x += 6 * scale;
        text++;
    }
}

int gfx_text_width(const char *text, int scale)
{
    int length = 0;

    while (*text++)
        length++;

    return length ? (length * 6 - 1) * scale : 0;
}
