#include "music.h"

#include "fatfs.h"
#include "player.h"

static track_index_t idx;
static track_match_t cur;
static bool have_track;
static float cadence;

static bool load_index(void)
{
    FIL f;
    char buf[128], line[96];
    size_t n = 0;
    UINT got;

    track_index_clear(&idx);
    if (f_open(&f, TRACK_INDEX_FILE, FA_READ) != FR_OK)
        return false;
    while (f_read(&f, buf, sizeof(buf), &got) == FR_OK && got > 0) {
        for (UINT i = 0; i < got; i++) {
            if (buf[i] == '\n') {
                track_index_add_line(&idx, line, n);
                n = 0;
            } else if (n < sizeof(line)) {
                line[n++] = buf[i];
            }
        }
    }
    if (n) track_index_add_line(&idx, line, n);
    f_close(&f);
    return idx.count > 0;
}

bool music_init(void)
{
    if (!player_init()) return false;
    return load_index();
}

void music_set_cadence(float spm)
{
    cadence = spm;
}

void music_task(void)
{
    player_task();
    if (cadence <= 0.0f) return;

    player_state_t s = player_state();
    if (s == PLAYER_PAUSED) return;
    if (have_track && s == PLAYER_PLAYING && track_update_ratio(&cur, cadence)) {
        player_set_ratio(cur.ratio);
        return;
    }

    track_match_t m;
    const track_t *skip = (have_track && s == PLAYER_ENDED) ? cur.track : NULL;
    if (!track_select(&idx, cadence, skip, &m) && !(skip && track_select(&idx, cadence, NULL, &m)))
        return;

    bool same = have_track && s == PLAYER_PLAYING && m.track == cur.track;
    cur = m;
    have_track = true;
    player_set_ratio(m.ratio);
    if (!same && !player_play(m.track->file))
        have_track = false;
}

const track_match_t *music_current(void)
{
    return have_track ? &cur : NULL;
}

const track_index_t *music_index(void)
{
    return &idx;
}
