/*
 * gfx.c - framebuffer drawing primitives (direct pixel writes)
 */
#include "bcm2835.h"
#include "framebuffer.h"
#include "font.h"
#include "gfx.h"

static volatile uint32_t *s_fb;
static uint32_t s_width;
static uint32_t s_height;
static uint32_t s_pixels_per_row;

/* Called once from kernel_main after framebuffer_init(). */
void gfx_init(void)
{
    s_fb = (volatile uint32_t *)framebuffer_address();
    s_width = framebuffer_width();
    s_height = framebuffer_height();
    s_pixels_per_row = framebuffer_pitch() / 4;
}

void gfx_set_pixel(int x, int y, uint32_t color)
{
    if (x < 0 || y < 0 || (uint32_t)x >= s_width || (uint32_t)y >= s_height) {
        return;
    }
    s_fb[(uint32_t)y * s_pixels_per_row + (uint32_t)x] = color;
}

void gfx_fill_rect(int x, int y, int w, int h, uint32_t color)
{
    int yy;
    for (yy = y; yy < y + h; yy++) {
        int xx;
        for (xx = x; xx < x + w; xx++) {
            gfx_set_pixel(xx, yy, color);
        }
    }
}

void gfx_fill_screen(uint32_t color)
{
    uint32_t row, col;
    for (row = 0; row < s_height; row++) {
        for (col = 0; col < s_width; col++) {
            s_fb[row * s_pixels_per_row + col] = color;
        }
    }
}

void gfx_draw_char(int x, int y, char c, uint32_t color, int scale)
{
    const uint8_t *glyph;
    int row, col;

    if (scale < 1) {
        scale = 1;
    }

    if ((unsigned char)c < FONT_FIRST || (unsigned char)c >= FONT_FIRST + FONT_COUNT) {
        glyph = FONT8X8[0];   /* space */
    } else {
        glyph = FONT8X8[(unsigned char)c - FONT_FIRST];
    }

    for (row = 0; row < FONT_HEIGHT; row++) {
        uint8_t bits = glyph[row];
        for (col = 0; col < FONT_WIDTH; col++) {
            /* font8x8_basic stores row bits with bit 0 = leftmost pixel. */
            if (bits & (1u << col)) {
                gfx_fill_rect(x + col * scale, y + row * scale, scale, scale, color);
            }
        }
    }
}

void gfx_draw_text(int x, int y, const char *s, uint32_t color, int scale)
{
    int cursor = x;
    while (*s) {
        if (*s == '\n') {
            y += FONT_HEIGHT * scale;
            cursor = x;
            s++;
            continue;
        }
        gfx_draw_char(cursor, y, *s, color, scale);
        cursor += FONT_WIDTH * scale;
        s++;
    }
}

int gfx_text_width(const char *s, int scale)
{
    int n = 0;
    if (scale < 1) {
        scale = 1;
    }
    while (*s) {
        n++;
        s++;
    }
    return n * FONT_WIDTH * scale;
}
