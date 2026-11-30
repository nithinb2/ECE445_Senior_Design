#ifndef PLAYER_H
#define PLAYER_H

#include <stdbool.h>
#include <stdint.h>
#include "audio_fx.h"
#include "wsola.h"

#define PLAYER_HALF_FRAMES  (2 * WSOLA_HOP)   /* ~23 ms per DMA half */

typedef struct {
    uint32_t fills;
    uint32_t max_cycles;     /* longest refill of one DMA half; the budget is 23.2 ms */
    uint64_t busy_cycles;
} player_load_t;

typedef enum {
    PLAYER_STOPPED,
    PLAYER_PLAYING,
    PLAYER_PAUSED,
    PLAYER_ENDED,
} player_state_t;

bool player_init(void);                 /* mounts the SD card and starts I2S DMA (muted) */
bool player_play(const char *file);     /* 44.1 kHz 16-bit stereo WAV */
void player_stop(void);
void player_pause(bool pause);
void player_set_ratio(float ratio);     /* 0.90-1.10, >1 is faster */
player_state_t player_state(void);
bool player_mounted(void);
bool player_mount(void);                /* (re)mount the SD card, e.g. after it was inserted */
void player_task(void);                 /* call from the main loop */

audio_fx_t *player_fx(void);            /* volume and Target-mode low-pass, applied after WSOLA */
float player_position_s(void);
float player_duration_s(void);
uint32_t player_underruns(void);        /* DMA halves played before they were refilled */
const player_load_t *player_load(void);
void player_reset_stats(void);

#endif
