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

bool track_fit(const track_t *t, float cadence_spm, track_match_t *out)
{
    bool found = false;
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
    return found;
}

bool track_select_step(const track_index_t *idx, float cadence_spm, const track_t *from, int dir, track_match_t *out)
{
    int n = idx->count;
    if (n == 0) return false;
    int start = from ? (int)(from - idx->tracks) : (dir > 0 ? -1 : 0);
    for (int k = 1; k <= n; k++) {
        int i = ((start + dir * k) % n + n) % n;
        const track_t *t = &idx->tracks[i];
        if (t == from && n > 1) continue;
        if (cadence_spm <= 0.0f) {
            out->track = t;
            out->multiplier = 1.0f;
            out->ratio = 1.0f;
            return true;
        }
        if (track_fit(t, cadence_spm, out)) return true;
    }
    return false;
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
