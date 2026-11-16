#ifndef GFX_H
#define GFX_H

#include <stdbool.h>
#include <stdint.h>

#include "oled_drv.h"

typedef struct
{
    uint8_t pixels[OLED_BUFFER_SIZE];
} gfx_canvas_t;

typedef enum
{
    GFX_BLACK = 0,
    GFX_WHITE = 1
} gfx_color_t;

typedef enum
{
    GFX_ALIGN_LEFT = 0,
    GFX_ALIGN_CENTER,
    GFX_ALIGN_RIGHT
} gfx_align_t;

void gfx_fill(gfx_canvas_t *canvas, gfx_color_t color);
void gfx_draw_pixel(gfx_canvas_t *canvas, int16_t x, int16_t y, gfx_color_t color);
void gfx_fill_rect(gfx_canvas_t *canvas, int16_t x, int16_t y, int16_t w, int16_t h, gfx_color_t color);
void gfx_draw_hline(gfx_canvas_t *canvas, int16_t x, int16_t y, int16_t w, gfx_color_t color);

int16_t gfx_draw_char(gfx_canvas_t *canvas, int16_t x, int16_t y, char ch, uint8_t scale, gfx_color_t color);
int16_t gfx_draw_text(gfx_canvas_t *canvas, int16_t x, int16_t y, const char *text, uint8_t scale, gfx_color_t color);
int16_t gfx_text_width(const char *text, uint8_t scale);
void    gfx_draw_text_aligned(gfx_canvas_t *canvas, int16_t y, const char *text, uint8_t scale,
                              gfx_align_t align, gfx_color_t color);

const uint8_t *gfx_frame(const gfx_canvas_t *canvas);

#endif
