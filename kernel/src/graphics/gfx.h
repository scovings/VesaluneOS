#ifndef VELA_GFX_H
#define VELA_GFX_H

#include <stdint.h>
#include <stdbool.h>
#include <limine.h>

#define RGB(r, g, b) \
    (((uint32_t)(r) << 16) | \
     ((uint32_t)(g) << 8) | \
      (uint32_t)(b))

bool gfx_init(struct limine_framebuffer *fb);

uint32_t gfx_width(void);
uint32_t gfx_height(void);

void gfx_pixel(int x, int y, uint32_t color);
void gfx_rect(int x, int y, int w, int h,
              uint32_t color);
void gfx_clear(uint32_t color);
void gfx_gradient(uint32_t top, uint32_t bottom);

void gfx_text(int x, int y, const char *text,
              int scale, uint32_t color);

int gfx_text_width(const char *text, int scale);

#endif
