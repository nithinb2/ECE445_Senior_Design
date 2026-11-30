#ifndef TRACK_SELECT_H
#define TRACK_SELECT_H

#include <stdbool.h>
#include "track_index.h"

#define TRACK_MAX_STRETCH 0.10f

typedef struct {
    const track_t *track;
    float multiplier;   /* 1, 0.5 or 2: the track is played against cadence, half or double */
    float ratio;        /* WSOLA tempo ratio */
} track_match_t;

/* Closest track to the cadence (allowing half/double time) reachable within ±10% stretch. */
bool track_select(const track_index_t *idx, float cadence_spm, const track_t *exclude, track_match_t *out);

/* Best multiplier for one track; false if it can't reach the cadence within the stretch limit. */
bool track_fit(const track_t *t, float cadence_spm, track_match_t *out);

/* Next (dir 1) or previous (dir -1) track in index order after `from` that can reach the cadence.
   With cadence <= 0 every track qualifies and plays at its own tempo. */
bool track_select_step(const track_index_t *idx, float cadence_spm, const track_t *from, int dir, track_match_t *out);

/* Updates m->ratio for a new cadence. Returns false when the track can't follow and should be switched. */
bool track_update_ratio(track_match_t *m, float cadence_spm);

float track_playback_bpm(const track_match_t *m);

#endif
