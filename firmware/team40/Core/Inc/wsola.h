#ifndef WSOLA_H
#define WSOLA_H

#include <stddef.h>
#include <stdint.h>

#define WSOLA_CH          2
#define WSOLA_FRAME       1024
#define WSOLA_HOP         (WSOLA_FRAME / 2)
#define WSOLA_TOL         256
#define WSOLA_DECIM       4
#define WSOLA_BUF_FRAMES  3072

#define WSOLA_RATIO_MIN   0.90f
#define WSOLA_RATIO_MAX   1.10f

typedef struct {
    int16_t  in[WSOLA_BUF_FRAMES * WSOLA_CH];
    uint32_t base;
    uint32_t fill;
    uint32_t ana_pos;
    uint32_t ana_frac;
    uint32_t hop_q16;
    uint32_t prev;
    uint8_t  started;
    int16_t  tail[WSOLA_HOP * WSOLA_CH];   /* second half of the last windowed segment */
} wsola_t;

void     wsola_init(wsola_t *w);
void     wsola_reset(wsola_t *w);
void     wsola_set_ratio(wsola_t *w, float ratio);
float    wsola_get_ratio(const wsola_t *w);

size_t   wsola_space(const wsola_t *w);
size_t   wsola_write(wsola_t *w, const int16_t *frames, size_t n_frames);
int      wsola_ready(const wsola_t *w);
void     wsola_process(wsola_t *w, int16_t *out);

#endif
