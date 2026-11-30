#ifndef MUSIC_H
#define MUSIC_H

#include <stdbool.h>
#include <stdint.h>
#include "track_select.h"

#define MUSIC_TARGET_MIN     140
#define MUSIC_TARGET_MAX     190
#define MUSIC_TARGET_DEFAULT 170
#define MUSIC_SLEW_SPM_S     4.0f    /* how fast playback tempo follows a cadence change */

typedef enum { MODE_FOLLOW, MODE_TARGET } music_mode_t;
typedef enum { MUSIC_STOPPED, MUSIC_PLAYING, MUSIC_PAUSED } music_state_t;

bool music_init(void);                          /* player_init + load INDEX.CSV */
void music_task(uint32_t now_ms);               /* call from the main loop */

/* Runner cadence. While invalid the last valid value is held. */
void music_set_cadence(float spm, bool valid);

void music_play_pause(void);
void music_next(void);
void music_prev(void);
void music_set_mode(music_mode_t m);
void music_set_target(int spm);                 /* clamped to 140-190 */
void music_volume_step(int d);
void music_set_volume(int level);               /* 0-15 */

music_state_t music_state(void);
music_mode_t music_mode(void);
int   music_target(void);
int   music_volume(void);
float music_tempo(void);                        /* BPM the beat is playing at, 0 when stopped */
float music_follow_spm(void);                   /* cadence the tempo is following (after slew) */
float music_muffle(void);                       /* Target-mode low-pass, 0 clear to 1 fully muffled */
const char *music_error(void);                  /* NULL when OK */
const track_match_t *music_current(void);
const track_index_t *music_index(void);
uint32_t music_switches(void);                  /* automatic track changes because the stretch ran out */

#endif
