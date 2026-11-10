#ifndef MUSIC_H
#define MUSIC_H

#include <stdbool.h>
#include "track_select.h"

bool music_init(void);                  /* player_init + load INDEX.CSV */
void music_set_cadence(float spm);      /* steps per minute from the IMU */
void music_task(void);                  /* call from the main loop */
const track_match_t *music_current(void);
const track_index_t *music_index(void);

#endif
