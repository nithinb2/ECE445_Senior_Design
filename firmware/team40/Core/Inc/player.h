#ifndef PLAYER_H
#define PLAYER_H

#include <stdbool.h>
#include "wsola.h"

#define PLAYER_HALF_FRAMES  (2 * WSOLA_HOP)   /* ~23 ms per DMA half */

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
void player_task(void);                 /* call from the main loop */

#endif
