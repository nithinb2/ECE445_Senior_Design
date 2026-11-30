/* Time-critical: keep it optimized even in a -O0 Debug build. */
#pragma GCC optimize("O2")

#include "gfx.h"

#include <string.h>

#include "font.h"

void gfx_clear(gfx_t *g)
{
    memset(g->px, 0, sizeof(g->px));
}

void gfx_pixel(gfx_t *g, int x, int y, bool on)
{
    if (x < 0 || x >= GFX_W || y < 0 || y >= GFX_H) return;
    uint8_t m = (uint8_t)(1u << (y & 7));
    if (on) g->px[(y >> 3) * GFX_W + x] |= m;
    else g->px[(y >> 3) * GFX_W + x] &= (uint8_t)~m;
}

bool gfx_get(const gfx_t *g, int x, int y)
{
    if (x < 0 || x >= GFX_W || y < 0 || y >= GFX_H) return false;
    return g->px[(y >> 3) * GFX_W + x] & (1u << (y & 7));
}

void gfx_hline(gfx_t *g, int x0, int x1, int y)
{
    for (int x = x0; x <= x1; x++) gfx_pixel(g, x, y, true);
}

void gfx_vline(gfx_t *g, int x, int y0, int y1)
{
    for (int y = y0; y <= y1; y++) gfx_pixel(g, x, y, true);
}

void gfx_rect(gfx_t *g, int x, int y, int w, int h)
{
    gfx_hline(g, x, x + w - 1, y);
    gfx_hline(g, x, x + w - 1, y + h - 1);
    gfx_vline(g, x, y, y + h - 1);
    gfx_vline(g, x + w - 1, y, y + h - 1);
}

void gfx_fill(gfx_t *g, int x, int y, int w, int h, bool on)
{
    for (int j = y; j < y + h; j++)
        for (int i = x; i < x + w; i++) gfx_pixel(g, i, j, on);
}

void gfx_invert(gfx_t *g, int x, int y, int w, int h)
{
    for (int j = y; j < y + h; j++)
        for (int i = x; i < x + w; i++) gfx_pixel(g, i, j, !gfx_get(g, i, j));
}

int gfx_text(gfx_t *g, int x, int y, const char *s)
{
    for (; *s; s++, x += 6) {
        unsigned c = (unsigned char)*s;
        if (c < 32 || c > 126) c = '?';
        const uint8_t *col = font5x7[c - 32];
        for (int i = 0; i < 5; i++)
            for (int b = 0; b < 7; b++)
                if (col[i] & (1u << b)) gfx_pixel(g, x + i, y + b, true);
    }
    return x;
}

int gfx_text_big(gfx_t *g, int x, int y, const char *s)
{
    for (; *s; s++, x += 11) {
        const char *p = strchr(font10x20_chars, *s);
        if (!p || !*s) continue;
        const uint8_t *col = font10x20[p - font10x20_chars];
        for (int i = 0; i < 10; i++)
            for (int b = 0; b < 16; b++)
                if (col[i * 2 + (b >> 3)] & (1u << (b & 7))) gfx_pixel(g, x + i, y + b, true);
    }
    return x;
}

int gfx_text_width(const char *s)
{
    int n = (int)strlen(s);
    return n ? n * 6 - 1 : 0;
}

int gfx_text_big_width(const char *s)
{
    int n = (int)strlen(s);
    return n ? n * 11 - 1 : 0;
}
