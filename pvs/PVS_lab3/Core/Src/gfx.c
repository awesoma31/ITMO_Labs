#include "gfx.h"
#include "font5x7.h"

#include <stddef.h>
#include <string.h>

#define GFX_CHAR_SPACING 1

void gfx_fill(gfx_canvas_t *canvas, gfx_color_t color)
{
    if (canvas != NULL)
    {
        memset(canvas->pixels, (color == GFX_WHITE) ? 0xFF : 0x00, sizeof(canvas->pixels));
    }
}

void gfx_draw_pixel(gfx_canvas_t *canvas, int16_t x, int16_t y, gfx_color_t color)
{
    uint8_t *cell;
    uint8_t  mask;

    if (canvas == NULL || x < 0 || y < 0 || x >= (int16_t)OLED_WIDTH || y >= (int16_t)OLED_HEIGHT)
    {
        return;
    }

    cell = &canvas->pixels[(uint32_t)(y / 8) * OLED_WIDTH + (uint32_t)x];
    mask = (uint8_t)(1u << (y % 8));

    if (color == GFX_WHITE)
    {
        *cell |= mask;
    }
    else
    {
        *cell &= (uint8_t)~mask;
    }
}

void gfx_fill_rect(gfx_canvas_t *canvas, int16_t x, int16_t y, int16_t w, int16_t h, gfx_color_t color)
{
    for (int16_t row = y; row < y + h; row++)
    {
        for (int16_t col = x; col < x + w; col++)
        {
            gfx_draw_pixel(canvas, col, row, color);
        }
    }
}

void gfx_draw_hline(gfx_canvas_t *canvas, int16_t x, int16_t y, int16_t w, gfx_color_t color)
{
    gfx_fill_rect(canvas, x, y, w, 1, color);
}

int16_t gfx_draw_char(gfx_canvas_t *canvas, int16_t x, int16_t y, char ch, uint8_t scale, gfx_color_t color)
{
    const uint8_t *glyph = font5x7_glyph(ch);
    int16_t        s     = (int16_t)((scale == 0u) ? 1u : scale);

    for (uint8_t col = 0u; col < FONT5X7_WIDTH; col++)
    {
        for (uint8_t row = 0u; row < FONT5X7_HEIGHT; row++)
        {
            if ((glyph[col] & (1u << row)) != 0u)
            {
                gfx_fill_rect(canvas, (int16_t)(x + col * s), (int16_t)(y + row * s), s, s, color);
            }
        }
    }

    return (int16_t)((FONT5X7_WIDTH + GFX_CHAR_SPACING) * s);
}

int16_t gfx_draw_text(gfx_canvas_t *canvas, int16_t x, int16_t y, const char *text, uint8_t scale, gfx_color_t color)
{
    int16_t start = x;

    if (text == NULL)
    {
        return 0;
    }

    while (*text != '\0')
    {
        x = (int16_t)(x + gfx_draw_char(canvas, x, y, *text, scale, color));
        text++;
    }

    return (int16_t)(x - start);
}

int16_t gfx_text_width(const char *text, uint8_t scale)
{
    int16_t s = (int16_t)((scale == 0u) ? 1u : scale);
    size_t  n = (text != NULL) ? strlen(text) : 0u;

    if (n == 0u)
    {
        return 0;
    }

    return (int16_t)(((int16_t)n * (int16_t)(FONT5X7_WIDTH + GFX_CHAR_SPACING) - GFX_CHAR_SPACING) * s);
}

void gfx_draw_text_aligned(gfx_canvas_t *canvas, int16_t y, const char *text, uint8_t scale,
                           gfx_align_t align, gfx_color_t color)
{
    int16_t width = gfx_text_width(text, scale);
    int16_t x     = 0;

    if (align == GFX_ALIGN_CENTER)
    {
        x = (int16_t)(((int16_t)OLED_WIDTH - width) / 2);
    }
    else if (align == GFX_ALIGN_RIGHT)
    {
        x = (int16_t)((int16_t)OLED_WIDTH - width);
    }

    (void)gfx_draw_text(canvas, x, y, text, scale, color);
}

const uint8_t *gfx_frame(const gfx_canvas_t *canvas)
{
    return (canvas != NULL) ? canvas->pixels : NULL;
}
