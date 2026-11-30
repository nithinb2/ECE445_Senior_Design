#ifndef GFX_H_INCLUDED
#define GFX_H_INCLUDED

#include <stdbool.h>
#include <stdint.h>

#define GFX_W 128
#define GFX_H 64

/* SSD1306 page layout: byte = 8 vertical pixels, LSB at the top. */
typedef struct {
    uint8_t px[GFX_W * GFX_H / 8];
} gfx_t;

void gfx_clear(gfx_t *g);
void gfx_pixel(gfx_t *g, int x, int y, bool on);
bool gfx_get(const gfx_t *g, int x, int y);
void gfx_hline(gfx_t *g, int x0, int x1, int y);
void gfx_vline(gfx_t *g, int x, int y0, int y1);
void gfx_rect(gfx_t *g, int x, int y, int w, int h);
void gfx_fill(gfx_t *g, int x, int y, int w, int h, bool on);
int  gfx_text(gfx_t *g, int x, int y, const char *s);        /* 5x7, 6 px pitch; returns end x */
int  gfx_text_big(gfx_t *g, int x, int y, const char *s);    /* 10x20 digits, 11 px pitch */
int  gfx_text_width(const char *s);
int  gfx_text_big_width(const char *s);
void gfx_invert(gfx_t *g, int x, int y, int w, int h);

#endif
