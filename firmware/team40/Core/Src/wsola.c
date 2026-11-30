/* Runs every 11.6 ms on the board: keep it optimized even in a -O0 Debug build. */
#pragma GCC optimize("O2")

#include "wsola.h"

#include <math.h>
#include <string.h>
#if defined(__ARM_FEATURE_DSP)
#include <arm_acle.h>
#endif

#define REF_D   (WSOLA_FRAME / WSOLA_DECIM)
#define REG_D   ((2 * WSOLA_TOL + WSOLA_FRAME) / WSOLA_DECIM + 1)
#define FINE_N  (WSOLA_FRAME + 2 * (WSOLA_DECIM - 1))

static int16_t win[WSOLA_FRAME];
static int16_t ref_d[REF_D];
static int16_t reg_d[REG_D];
static int16_t ref_m[WSOLA_FRAME];      /* full-rate mono for the fine search */
static int16_t reg_m[FINE_N];

static inline int16_t sat16(int32_t x)
{
    if (x > 32767) return 32767;
    if (x < -32768) return -32768;
    return (int16_t)x;
}

static inline int32_t mono(const wsola_t *w, uint32_t abs_idx)
{
    const int16_t *s = &w->in[(abs_idx - w->base) * WSOLA_CH];
    return ((int32_t)s[0] + s[1]) >> 1;
}

/* Decimated mono scaled to 12 bits so 256-term correlations fit in 32 bits. */
static int16_t mono_decim(const wsola_t *w, uint32_t abs_idx)
{
    int32_t sum = 0;
    for (int i = 0; i < WSOLA_DECIM; i++)
        sum += mono(w, abs_idx + i);
    return (int16_t)(sum / (WSOLA_DECIM * 16));
}

static float match_score(float corr, float energy)
{
    if (corr <= 0.0f) return -1.0f;
    return corr * corr / (energy + 1.0f);
}

/* n is a multiple of 4. On the Cortex-M4 two products per SMLAD instruction. */
static int32_t dot16(const int16_t *a, const int16_t *b, int n)
{
    int32_t s = 0;
#if defined(__ARM_FEATURE_DSP)
    for (int k = 0; k < n; k += 4) {
        int32_t a0, a1, b0, b1;
        memcpy(&a0, a + k, 4);
        memcpy(&a1, a + k + 2, 4);
        memcpy(&b0, b + k, 4);
        memcpy(&b1, b + k + 2, 4);
        s = __smlad(a0, b0, s);
        s = __smlad(a1, b1, s);
    }
#else
    for (int k = 0; k < n; k++)
        s += a[k] * b[k];
#endif
    return s;
}

void wsola_init(wsola_t *w)
{
    for (int i = 0; i < WSOLA_FRAME; i++)
        win[i] = (int16_t)lrintf(32767.0f * 0.5f * (1.0f - cosf(6.2831853f * i / WSOLA_FRAME)));
    wsola_reset(w);
    wsola_set_ratio(w, 1.0f);
}

void wsola_reset(wsola_t *w)
{
    w->base = 0;
    w->fill = 0;
    w->ana_pos = 0;
    w->ana_frac = 0;
    w->prev = 0;
    w->started = 0;
    memset(w->tail, 0, sizeof(w->tail));
}

void wsola_set_ratio(wsola_t *w, float ratio)
{
    if (ratio < WSOLA_RATIO_MIN) ratio = WSOLA_RATIO_MIN;
    if (ratio > WSOLA_RATIO_MAX) ratio = WSOLA_RATIO_MAX;
    w->hop_q16 = (uint32_t)(ratio * WSOLA_HOP * 65536.0f);
}

float wsola_get_ratio(const wsola_t *w)
{
    return (float)w->hop_q16 / (WSOLA_HOP * 65536.0f);
}

size_t wsola_space(const wsola_t *w)
{
    return WSOLA_BUF_FRAMES - w->fill;
}

size_t wsola_write(wsola_t *w, const int16_t *frames, size_t n_frames)
{
    size_t n = wsola_space(w);
    if (n_frames < n) n = n_frames;
    memcpy(&w->in[w->fill * WSOLA_CH], frames, n * WSOLA_CH * sizeof(int16_t));
    w->fill += n;
    return n;
}

int wsola_ready(const wsola_t *w)
{
    uint32_t end = w->base + w->fill;
    uint32_t need = w->ana_pos + WSOLA_FRAME;
    if (w->started) {
        uint32_t a = w->ana_pos + WSOLA_TOL + WSOLA_FRAME;
        uint32_t b = w->prev + WSOLA_HOP + WSOLA_FRAME;
        need = a > b ? a : b;
    }
    return end >= need;
}

/* Two-stage search: coarse on decimated mono, then full-rate refinement. */
static uint32_t find_segment(const wsola_t *w, uint32_t target)
{
    uint32_t end = w->base + w->fill;
    uint32_t lo = target > WSOLA_TOL ? target - WSOLA_TOL : 0;
    uint32_t hi = target + WSOLA_TOL;
    if (lo < w->base) lo = w->base;
    if (hi + WSOLA_FRAME > end) hi = end - WSOLA_FRAME;
    if (hi < lo) hi = lo;

    uint32_t nat = w->prev + WSOLA_HOP;
    for (int k = 0; k < REF_D; k++)
        ref_d[k] = mono_decim(w, nat + (uint32_t)k * WSOLA_DECIM);

    uint32_t n_reg = (hi - lo + WSOLA_FRAME) / WSOLA_DECIM;
    for (uint32_t j = 0; j < n_reg; j++)
        reg_d[j] = mono_decim(w, lo + j * WSOLA_DECIM);

    int32_t energy = 0;
    for (int k = 0; k < REF_D; k++)
        energy += (int32_t)reg_d[k] * reg_d[k];

    uint32_t n_off = (hi - lo) / WSOLA_DECIM + 1;
    uint32_t best_c = 0;
    float best = -2.0f;
    for (uint32_t c = 0; c < n_off; c++) {
        float s = match_score((float)dot16(ref_d, &reg_d[c], REF_D), (float)energy);
        if (s > best) { best = s; best_c = c; }
        if (c + REF_D < n_reg)
            energy += (int32_t)reg_d[c + REF_D] * reg_d[c + REF_D] - (int32_t)reg_d[c] * reg_d[c];
    }

    /* Refine around the coarse hit at full rate (mono scaled to 11 bits to keep the sums in 32 bits). */
    uint32_t coarse = lo + best_c * WSOLA_DECIM;
    uint32_t p0 = coarse > lo + (WSOLA_DECIM - 1) ? coarse - (WSOLA_DECIM - 1) : lo;
    uint32_t p1 = coarse + (WSOLA_DECIM - 1) < hi ? coarse + (WSOLA_DECIM - 1) : hi;
    for (int i = 0; i < WSOLA_FRAME; i++)
        ref_m[i] = (int16_t)(mono(w, nat + i) >> 5);
    for (uint32_t i = 0; i < p1 - p0 + WSOLA_FRAME; i++)
        reg_m[i] = (int16_t)(mono(w, p0 + i) >> 5);

    uint32_t pos = coarse;
    best = -2.0f;
    for (uint32_t p = p0; p <= p1; p++) {
        const int16_t *r = &reg_m[p - p0];
        float s = match_score((float)dot16(ref_m, r, WSOLA_FRAME), (float)dot16(r, r, WSOLA_FRAME));
        if (s > best) { best = s; pos = p; }
    }
    return pos;
}

void wsola_process(wsola_t *w, int16_t *out)
{
    uint32_t pos = w->started ? find_segment(w, w->ana_pos) : w->ana_pos;

    /* 50% overlap-add with a periodic Hann window: the halves sum to unity gain. */
    const int16_t *src = &w->in[(pos - w->base) * WSOLA_CH];
    for (int i = 0; i < WSOLA_HOP; i++)
        for (int ch = 0; ch < WSOLA_CH; ch++) {
            int k = i * WSOLA_CH + ch;
            out[k] = sat16(w->tail[k] + (((int32_t)src[k] * win[i] + 16384) >> 15));
            w->tail[k] = (int16_t)(((int32_t)src[WSOLA_HOP * WSOLA_CH + k] * win[WSOLA_HOP + i] + 16384) >> 15);
        }

    w->prev = pos;
    w->started = 1;
    w->ana_frac += w->hop_q16;
    w->ana_pos += w->ana_frac >> 16;
    w->ana_frac &= 0xFFFF;

    uint32_t keep = w->prev + WSOLA_HOP;
    uint32_t search_lo = w->ana_pos > WSOLA_TOL ? w->ana_pos - WSOLA_TOL : 0;
    if (search_lo < keep) keep = search_lo;
    if (keep > w->base) {
        uint32_t drop = keep - w->base;
        if (drop > w->fill) drop = w->fill;
        memmove(w->in, &w->in[drop * WSOLA_CH], (w->fill - drop) * WSOLA_CH * sizeof(int16_t));
        w->base += drop;
        w->fill -= drop;
    }
}
