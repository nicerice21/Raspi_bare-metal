/*
 * gfx.h - simple framebuffer drawing primitives
 */
#ifndef GFX_H
#define GFX_H

#include <stdint.h>

/* Pack an 8-bit-per-channel color (32bpp framebuffer, 0xAABBGGRR).
 * The macro form is usable in constant (static initializer) contexts. */
#define GFX_RGB(r, g, b) \
    ((uint32_t)(r)) | ((uint32_t)(g) << 8) | ((uint32_t)(b) << 16) | 0xFF000000u

static inline uint32_t gfx_rgb(uint8_t r, uint8_t g, uint8_t b)
{
    return GFX_RGB(r, g, b);
}

/* Must be called once after framebuffer_init(). */
void gfx_init(void);

void gfx_set_pixel(int x, int y, uint32_t color);
void gfx_fill_rect(int x, int y, int w, int h, uint32_t color);
void gfx_fill_screen(uint32_t color);

void gfx_draw_char(int x, int y, char c, uint32_t color, int scale);
void gfx_draw_text(int x, int y, const char *s, uint32_t color, int scale);
int  gfx_text_width(const char *s, int scale);

#endif /* GFX_H */
