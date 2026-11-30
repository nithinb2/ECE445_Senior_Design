#include "ui.h"

#include <stdio.h>
#include <string.h>

/* printf-free formatting: newlib-nano has no %f by default. */
static void fmt_fixed(char *s, size_t n, float v, int decimals)
{
    int scale = decimals == 2 ? 100 : decimals == 1 ? 10 : 1;
    if (v > 9999.0f) v = 9999.0f;
    if (v < -9999.0f) v = -9999.0f;
    long x = (long)(v * scale + (v >= 0 ? 0.5f : -0.5f));
    if (decimals == 0) snprintf(s, n, "%ld", x);
    else snprintf(s, n, "%s%ld.%0*ld", x < 0 ? "-" : "", (x < 0 ? -x : x) / scale, decimals, (x < 0 ? -x : x) % scale);
}

static void battery(gfx_t *g, int pct)
{
    char s[8];
    int x = 128 - 15;
    gfx_rect(g, x, 0, 13, 7);
    gfx_fill(g, x + 13, 2, 2, 3, true);
    if (pct >= 0) gfx_fill(g, x + 2, 2, (pct * 9 + 50) / 100, 3, true);
    snprintf(s, sizeof(s), pct >= 0 ? "%d%%" : "--%%", pct);
    gfx_text(g, x - 2 - gfx_text_width(s), 0, s);
}

static void play_icon(gfx_t *g, int x, int y, int play)
{
    if (play == 1) {
        for (int i = 0; i < 4; i++) gfx_vline(g, x + i, y + i, y + 6 - i);
    } else if (play == 2) {
        gfx_fill(g, x, y, 2, 7, true);
        gfx_fill(g, x + 4, y, 2, 7, true);
    } else {
        gfx_fill(g, x, y + 1, 6, 6, true);
    }
}

static void bar(gfx_t *g, int x, int y, int w, float frac)
{
    gfx_rect(g, x, y, w, 5);
    int f = (int)((w - 2) * (frac < 0 ? 0 : frac > 1 ? 1 : frac) + 0.5f);
    gfx_fill(g, x + 1, y + 1, f, 3, true);
}

void ui_render(gfx_t *g, const ui_state_t *u)
{
    char s[48];
    gfx_clear(g);

    if (u->target_mode) snprintf(s, sizeof(s), "TARGET %d", u->target);
    else snprintf(s, sizeof(s), "FOLLOW");
    gfx_text(g, 0, 0, s);
    battery(g, u->battery);
    gfx_hline(g, 0, 127, 9);

    /* Cadence */
    if (u->cad_valid) fmt_fixed(s, sizeof(s), u->cad, 0);
    else snprintf(s, sizeof(s), "---");
    int x = gfx_text_big(g, 0, 13, s);
    gfx_text(g, x + 1, 19, "spm");
    int rx = 76;
    if (u->cad_sim) gfx_text(g, rx, 13, "SIM");
    if (!u->cad_valid) {
        gfx_text(g, rx, 21, u->cad_status ? u->cad_status : "");
    } else if (u->target_mode) {
        float d = u->cad - (float)u->target;
        long di = (long)(d + (d >= 0 ? 0.5f : -0.5f));
        snprintf(s, sizeof(s), "%+ld", di);
        gfx_text(g, rx, 21, s);
        if (u->muffle > 0.01f) bar(g, rx + 24, 22, 28, u->muffle);
    }

    /* Tempo */
    if (u->tempo > 0.0f) {
        char t[16], r[16];
        fmt_fixed(t, sizeof(t), u->tempo, 1);
        fmt_fixed(r, sizeof(r), u->ratio, 2);
        snprintf(s, sizeof(s), "%s BPM  x%s", t, r);
    } else {
        snprintf(s, sizeof(s), "--- BPM");
    }
    gfx_text(g, 0, 32, s);

    /* Track or problem */
    if (u->error) {
        int w = gfx_text_width(u->error);
        gfx_text(g, (128 - w) / 2, 42, u->error);
        gfx_invert(g, 0, 41, 128, 9);
    } else {
        snprintf(s, sizeof(s), "%.21s", u->title ? u->title : "");
        gfx_text(g, 0, 42, s);
        if (u->dur_s > 0.0f) {
            int w = (int)(128.0f * u->pos_s / u->dur_s);
            gfx_hline(g, 0, w > 127 ? 127 : w, 51);
        }
    }

    /* Bottom row */
    play_icon(g, 0, 56, u->play);
    gfx_text(g, 10, 56, "VOL");
    bar(g, 30, 57, 47, (float)u->volume / 15.0f);
    snprintf(s, sizeof(s), "%d", u->volume);
    gfx_text(g, 80, 56, s);

    if (u->banner) {
        int w = gfx_text_width(u->banner) + 8;
        int bx = (128 - w) / 2;
        gfx_fill(g, bx, 22, w, 13, false);
        gfx_rect(g, bx, 22, w, 13);
        gfx_text(g, bx + 4, 25, u->banner);
    }
}
