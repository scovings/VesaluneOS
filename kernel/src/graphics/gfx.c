#include <limits.h>
#include <stddef.h>

#include "gfx.h"

struct color_channel {
    uint32_t max_value;
    uint8_t shift;
};

static struct color_channel red;
static struct color_channel green;
static struct color_channel blue;
static volatile uint32_t *pixels;
static uint32_t width;
static uint32_t height;
static size_t stride;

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

static uint32_t decode_mask(uint8_t size, uint8_t shift,
                            struct color_channel *channel)
{
    if (!size || shift >= 32 || size > 32 - shift)
        return 0;

    channel->max_value = (uint32_t)((1ULL << size) - 1);
    channel->shift = shift;
    return channel->max_value << shift;
}

static uint32_t encode_channel(uint8_t value, struct color_channel channel)
{
    uint32_t scaled = (uint64_t)value * channel.max_value / 255;
    return scaled << channel.shift;
}

static uint32_t encode(uint32_t color)
{
    return encode_channel((color >> 16) & 255, red)
         | encode_channel((color >> 8) & 255, green)
         | encode_channel(color & 255, blue);
}

bool gfx_init(struct limine_framebuffer *fb)
{
    if (!fb || !fb->address ||
        fb->bpp != 32 ||
        fb->memory_model != LIMINE_FRAMEBUFFER_RGB ||
        !fb->width || fb->width > INT_MAX ||
        !fb->height || fb->height > INT_MAX)
        return false;

    uintptr_t address = (uintptr_t)fb->address;
    uint64_t row_bytes = fb->width * sizeof(uint32_t);

    /* Bound the byte span before converting pitch to a pixel stride. */

    if (address % _Alignof(uint32_t) ||
        fb->pitch % sizeof(uint32_t) ||
        fb->pitch < row_bytes ||
        fb->height > PTRDIFF_MAX / fb->pitch ||
        fb->height > (UINTPTR_MAX - address) / fb->pitch)
        return false;

    struct color_channel new_red, new_green, new_blue;
    uint32_t red_mask = decode_mask(fb->red_mask_size, fb->red_mask_shift,
                                   &new_red);
    uint32_t green_mask = decode_mask(fb->green_mask_size, fb->green_mask_shift,
                                     &new_green);
    uint32_t blue_mask = decode_mask(fb->blue_mask_size, fb->blue_mask_shift,
                                    &new_blue);

    if (!red_mask || !green_mask || !blue_mask ||
        (red_mask & green_mask) || (red_mask & blue_mask) ||
        (green_mask & blue_mask))
        return false;

    red = new_red;
    green = new_green;
    blue = new_blue;
    pixels = fb->address;
    width = fb->width;
    height = fb->height;
    stride = fb->pitch / sizeof(uint32_t);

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

    pixels[(size_t)y * stride + (size_t)x] = encode(color);
}

void gfx_rect(int x, int y, int w, int h,
              uint32_t color)
{
    if (w <= 0 || h <= 0)
        return;

    int x0 = x < 0 ? 0 : x;
    int y0 = y < 0 ? 0 : y;
    int64_t x1 = (int64_t)x + w;
    int64_t y1 = (int64_t)y + h;

    if (x1 > (int)width)
        x1 = width;

    if (y1 > (int)height)
        y1 = height;

    if (x0 >= x1 || y0 >= y1)
        return;

    uint32_t pixel = encode(color);

    for (int py = y0; py < y1; py++)
        for (int px = x0; px < x1; px++)
            pixels[(size_t)py * stride + (size_t)px] = pixel;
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

static const uint8_t lowercase_font[26][7] = {
    {0,0,14,1,15,17,15},     /* a */
    {16,16,30,17,17,17,30},  /* b */
    {0,0,14,16,16,17,14},    /* c */
    {1,1,15,17,17,17,15},    /* d */
    {0,0,14,17,31,16,14},    /* e */
    {6,9,8,28,8,8,8},       /* f */
    {0,0,15,17,15,1,14},     /* g */
    {16,16,30,17,17,17,17},  /* h */
    {4,0,12,4,4,4,14},       /* i */
    {2,0,6,2,2,18,12},       /* j */
    {16,16,18,20,24,20,18},  /* k */
    {12,4,4,4,4,4,14},       /* l */
    {0,0,26,21,21,21,21},    /* m */
    {0,0,30,17,17,17,17},    /* n */
    {0,0,14,17,17,17,14},    /* o */
    {0,0,30,17,30,16,16},    /* p */
    {0,0,15,17,15,1,1},      /* q */
    {0,0,22,25,16,16,16},    /* r */
    {0,0,15,16,14,1,30},     /* s */
    {8,8,28,8,8,9,6},        /* t */
    {0,0,17,17,17,19,13},    /* u */
    {0,0,17,17,17,10,4},     /* v */
    {0,0,17,17,21,21,10},    /* w */
    {0,0,17,10,4,10,17},     /* x */
    {0,0,17,17,15,1,14},     /* y */
    {0,0,31,2,4,8,31}        /* z */
};

static const uint8_t symbol_font[128][7] = {
    ['!']  = {4,4,4,4,4,0,4},
    ['"']  = {10,10,10,0,0,0,0},
    ['#']  = {10,31,10,10,31,10,0},
    ['$']  = {4,15,20,14,5,30,4},
    ['%']  = {17,2,4,8,17,0,0},
    ['&']  = {12,18,20,8,21,18,13},
    ['\''] = {4,4,8,0,0,0,0},
    ['(']  = {2,4,8,8,8,4,2},
    [')']  = {8,4,2,2,2,4,8},
    ['*']  = {0,21,14,31,14,21,0},
    ['+']  = {0,4,4,31,4,4,0},
    [',']  = {0,0,0,0,0,4,8},
    ['-']  = {0,0,0,14,0,0,0},
    ['.']  = {0,0,0,0,0,0,4},
    ['/']  = {1,2,2,4,8,8,16},
    [':']  = {0,4,0,0,4,0,0},
    [';']  = {0,4,0,0,4,4,8},
    ['<']  = {1,2,4,8,4,2,1},
    ['=']  = {0,31,0,31,0,0,0},
    ['>']  = {16,8,4,2,4,8,16},
    ['?']  = {14,17,1,2,4,0,4},
    ['@']  = {14,17,23,21,23,16,14},
    ['[']  = {14,8,8,8,8,8,14},
    ['\\'] = {16,8,8,4,2,2,1},
    [']']  = {14,2,2,2,2,2,14},
    ['^']  = {4,10,17,0,0,0,0},
    ['_']  = {0,0,0,0,0,0,31},
    ['`']  = {8,4,0,0,0,0,0},
    ['{']  = {2,4,4,8,4,4,2},
    ['|']  = {4,4,4,4,4,4,4},
    ['}']  = {8,4,4,2,4,4,8},
    ['~']  = {0,0,9,22,0,0,0}
};

static void draw_char(int x, int y, char c,
                      int scale, uint32_t color)
{
    const uint8_t *glyph;

    unsigned char ch = (unsigned char)c;

    if (ch >= 'A' && ch <= 'Z') {
        glyph = font[ch - 'A'];

    } else if (ch >= '0' && ch <= '9') {
        glyph = font[26 + ch - '0'];

    } else if (ch >= 'a' && ch <= 'z') {
        glyph = lowercase_font[ch - 'a'];

    } else if (ch >= 32 && ch <= 126) {
        glyph = symbol_font[ch];

    } else {
        glyph = symbol_font['?'];
    }

    for (int row = 0; row < 7; row++) {
        for (int col = 0; col < 5; col++) {

            if (glyph[row] & (1U << (4 - col))) {

                gfx_rect(
                    x + col * scale,
                    y + row * scale,
                    scale,
                    scale,
                    color
                );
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
