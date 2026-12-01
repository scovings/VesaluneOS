#include <assert.h>
#include <limits.h>
#include <stddef.h>

#include "graphics/gfx.h"

static uint32_t pixels[8];

static const struct limine_framebuffer standard = {
    .address = pixels,
    .width = 3,
    .height = 2,
    .pitch = 16,
    .bpp = 32,
    .memory_model = LIMINE_FRAMEBUFFER_RGB,
    .red_mask_size = 8,
    .red_mask_shift = 16,
    .green_mask_size = 8,
    .green_mask_shift = 8,
    .blue_mask_size = 8,
    .blue_mask_shift = 0,
};

static void test_layout(void)
{
    struct limine_framebuffer fb = standard;

    assert(!gfx_init(NULL));
    fb.width = 0;
    assert(!gfx_init(&fb));
    fb = standard;
    fb.height = (uint64_t)INT_MAX + 1;
    assert(!gfx_init(&fb));
    fb = standard;
    fb.width = UINT64_MAX;
    assert(!gfx_init(&fb));
    fb = standard;
    fb.pitch = 0;
    assert(!gfx_init(&fb));
    fb.pitch = 8;
    assert(!gfx_init(&fb));
    fb.pitch = 13;
    assert(!gfx_init(&fb));
    fb.pitch = UINT64_MAX - 3;
    assert(!gfx_init(&fb));
    fb = standard;
    fb.address = (unsigned char *)pixels + 1;
    assert(!gfx_init(&fb));
    fb.address = (void *)(UINTPTR_MAX - 3);
    assert(!gfx_init(&fb));
}

static void test_masks(void)
{
    struct limine_framebuffer fb = standard;

    fb.red_mask_size = 0;
    assert(!gfx_init(&fb));
    fb.red_mask_size = 64;
    assert(!gfx_init(&fb));
    fb = standard;
    fb.red_mask_shift = 32;
    assert(!gfx_init(&fb));
    fb.red_mask_shift = 25;
    assert(!gfx_init(&fb));
    fb.red_mask_shift = 15;
    assert(!gfx_init(&fb));
    fb = standard;
    fb.blue_mask_shift = fb.green_mask_shift;
    assert(!gfx_init(&fb));
    fb.blue_mask_shift = fb.red_mask_shift;
    assert(!gfx_init(&fb));

    fb = standard;
    fb.red_mask_shift = 0;
    fb.blue_mask_shift = 16;
    assert(gfx_init(&fb));
    gfx_pixel(0, 0, RGB(0x12, 0x34, 0x56));
    assert(pixels[0] == 0x563412);

    fb.red_mask_size = 10;
    fb.red_mask_shift = 22;
    fb.green_mask_size = 10;
    fb.green_mask_shift = 12;
    fb.blue_mask_size = 10;
    fb.blue_mask_shift = 2;
    assert(gfx_init(&fb));
    gfx_pixel(0, 0, RGB(255, 128, 0));
    assert(pixels[0] == 0xffe01000);

    fb.blue_mask_shift = 32;
    assert(!gfx_init(&fb));
    gfx_pixel(0, 0, RGB(0, 0, 255));
    assert(pixels[0] == 0xffc);
}

static void test_clipping(void)
{
    struct limine_framebuffer fb = standard;
    assert(gfx_init(&fb));
    gfx_clear(0);

    gfx_pixel(-1, 0, 1);
    gfx_pixel(3, 0, 1);
    gfx_pixel(0, 2, 1);
    gfx_rect(INT_MAX - 1, INT_MAX - 1, INT_MAX, INT_MAX, 1);
    gfx_rect(INT_MIN, INT_MIN, INT_MAX, INT_MAX, 1);
    gfx_rect(0, 0, 0, 2, 1);
    for (unsigned int i = 0; i < 8; i++)
        assert(pixels[i] == 0);

    gfx_rect(-1, -1, 2, 2, 2);
    assert(pixels[0] == 2 && pixels[1] == 0 && pixels[4] == 0);
    gfx_rect(1, 1, INT_MAX, INT_MAX, 3);
    assert(pixels[5] == 3 && pixels[6] == 3);
    assert(pixels[3] == 0 && pixels[4] == 0 && pixels[7] == 0);
}

int main(void)
{
    gfx_rect(0, 0, 1, 1, 1);
    test_layout();
    test_masks();
    test_clipping();
    return 0;
}
