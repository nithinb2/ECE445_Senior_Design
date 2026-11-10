#include "track_select.h"

#include <math.h>

static const float multipliers[] = { 1.0f, 0.5f, 2.0f };

bool track_select(const track_index_t *idx, float cadence_spm, const track_t *exclude, track_match_t *out)
{
    bool found = false;
    for (int i = 0; i < idx->count; i++) {
        const track_t *t = &idx->tracks[i];
        if (t == exclude) continue;
        for (unsigned m = 0; m < sizeof(multipliers) / sizeof(multipliers[0]); m++) {
            float ratio = cadence_spm / (t->bpm * multipliers[m]);
            if (fabsf(ratio - 1.0f) > TRACK_MAX_STRETCH) continue;
            if (!found || fabsf(ratio - 1.0f) < fabsf(out->ratio - 1.0f)) {
                out->track = t;
                out->multiplier = multipliers[m];
                out->ratio = ratio;
                found = true;
            }
        }
    }
    return found;
}

bool track_update_ratio(track_match_t *m, float cadence_spm)
{
    float ratio = cadence_spm / (m->track->bpm * m->multiplier);
    if (fabsf(ratio - 1.0f) > TRACK_MAX_STRETCH) return false;
    m->ratio = ratio;
    return true;
}

float track_playback_bpm(const track_match_t *m)
{
    return m->track->bpm * m->multiplier * m->ratio;
}
