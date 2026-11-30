#include "music.h"

#include <math.h>
#include <string.h>

#include "fatfs.h"
#include "main.h"
#include "player.h"

#define HISTORY        8
#define RETRY_MS       2000u
#define RATIO_EPS      0.0005f

static track_index_t idx;
static track_match_t cur;
static bool have_track;
static music_state_t state;
static music_mode_t mode;
static int target = MUSIC_TARGET_DEFAULT;
static float cad_in, cad_follow, cad_now;
static bool cad_valid;
static uint32_t last_ms, last_retry, switches;
static const char *error;
static const track_t *hist[HISTORY];
static int n_hist;

static bool load_index(void)
{
    FIL f;
    char buf[128], line[128];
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

static bool card_present(void)
{
    return HAL_GPIO_ReadPin(SD_DETECT_GPIO_Port, SD_DETECT_Pin) == GPIO_PIN_RESET;
}

static bool open_library(void)
{
    error = NULL;
    if (!player_mount())
        error = card_present() ? "SD CARD ERROR" : "NO SD CARD";
    else if (!load_index())
        error = idx.count == 0 && f_stat(TRACK_INDEX_FILE, NULL) == FR_OK ? "NO TRACKS" : "NO INDEX.CSV";
    return error == NULL;
}

bool music_init(void)
{
    player_init();
    state = MUSIC_STOPPED;
    return open_library();
}

/* Tempo the music should play at; 0 means no cadence yet, so tracks play at their own tempo. */
static float desired(void)
{
    return mode == MODE_TARGET ? (float)target : cad_follow;
}

static void push_history(const track_t *t)
{
    if (!t) return;
    if (n_hist == HISTORY) {
        memmove(hist, hist + 1, (HISTORY - 1) * sizeof(hist[0]));
        n_hist--;
    }
    hist[n_hist++] = t;
}

static bool try_play(const track_match_t *m)
{
    cur = *m;
    have_track = true;
    player_set_ratio(cur.ratio);
    if (player_play(cur.track->file)) return true;
    have_track = false;
    return false;
}

/* Plays m, or the next tracks in order if a file won't open. */
static bool start(const track_match_t *m, bool remember)
{
    if (remember && have_track) push_history(cur.track);
    track_match_t t = *m;
    for (int tries = 0; tries < idx.count; tries++) {
        if (try_play(&t)) {
            state = MUSIC_PLAYING;
            return true;
        }
        if (!card_present()) break;
        float d = desired();
        if (!track_select_step(&idx, d, t.track, 1, &t) && !track_select_step(&idx, 0.0f, t.track, 1, &t)) break;
        if (d <= 0.0f) t.ratio = 1.0f;
    }
    state = MUSIC_STOPPED;
    error = card_present() ? "NO PLAYABLE WAV" : "NO SD CARD";
    last_retry = last_ms;
    return false;
}

static bool pick_first(track_match_t *m)
{
    float d = desired();
    if (d > 0.0f && track_select(&idx, d, NULL, m)) return true;
    return track_select_step(&idx, d, NULL, 1, m) || track_select_step(&idx, 0.0f, NULL, 1, m);
}

void music_play_pause(void)
{
    if (state == MUSIC_PLAYING) {
        player_pause(true);
        state = MUSIC_PAUSED;
    } else if (state == MUSIC_PAUSED) {
        player_pause(false);
        state = MUSIC_PLAYING;
    } else if (!error && idx.count) {
        track_match_t m;
        if (pick_first(&m)) start(&m, false);
    }
}

void music_next(void)
{
    if (error || !idx.count) return;
    track_match_t m;
    float d = desired();
    if (track_select_step(&idx, d, have_track ? cur.track : NULL, 1, &m) ||
        track_select_step(&idx, 0.0f, have_track ? cur.track : NULL, 1, &m)) {
        if (d <= 0.0f) m.ratio = 1.0f;
        start(&m, true);
    }
}

void music_prev(void)
{
    if (error || !idx.count) return;
    track_match_t m;
    float d = desired();
    while (n_hist > 0) {
        const track_t *t = hist[--n_hist];
        if (d <= 0.0f) {
            m = (track_match_t){ t, 1.0f, 1.0f };
            start(&m, false);
            return;
        }
        if (track_fit(t, d, &m)) {
            start(&m, false);
            return;
        }
    }
    if (track_select_step(&idx, d, have_track ? cur.track : NULL, -1, &m)) start(&m, false);
}

void music_set_mode(music_mode_t m)
{
    mode = m;
}

void music_set_target(int spm)
{
    if (spm < MUSIC_TARGET_MIN) spm = MUSIC_TARGET_MIN;
    if (spm > MUSIC_TARGET_MAX) spm = MUSIC_TARGET_MAX;
    target = spm;
}

void music_volume_step(int d)
{
    music_set_volume(fx_volume(player_fx()) + d);
}

void music_set_volume(int level)
{
    fx_set_volume(player_fx(), level);
}

void music_set_cadence(float spm, bool valid)
{
    cad_valid = valid && spm > 0.0f;
    cad_now = cad_valid ? spm : 0.0f;
    if (cad_valid) cad_in = spm;
}

static void follow(float dt)
{
    if (cad_in <= 0.0f) return;
    if (cad_follow <= 0.0f) {
        cad_follow = cad_in;      /* first cadence: jump straight to it */
        return;
    }
    float step = MUSIC_SLEW_SPM_S * dt;
    float d = cad_in - cad_follow;
    cad_follow += d > step ? step : d < -step ? -step : d;
}

/* Keep the current track on tempo, or switch when the stretch limit is reached. */
static void track_tempo(void)
{
    float d = desired();
    if (!have_track || d <= 0.0f) return;
    track_match_t m;
    if (track_fit(cur.track, d, &m)) {
        if (fabsf(m.ratio - cur.ratio) > RATIO_EPS || m.multiplier != cur.multiplier) {
            cur = m;
            player_set_ratio(cur.ratio);
        }
        return;
    }
    if (state != MUSIC_PLAYING) return;
    if (track_select(&idx, d, cur.track, &m)) {
        switches++;
        start(&m, true);
    }
}

static void feedback(void)
{
    audio_fx_t *fx = player_fx();
    if (mode == MODE_TARGET && cad_valid)
        fx_set_cutoff(fx, fx_cutoff_for_error(cad_now - (float)target));
    else
        fx_set_cutoff(fx, FX_LPF_OFF_HZ);
}

void music_task(uint32_t now)
{
    float dt = (float)(now - last_ms) * 0.001f;
    last_ms = now;
    player_task();

    if (error) {
        if (now - last_retry >= RETRY_MS) {
            last_retry = now;
            if (card_present() && open_library() && state == MUSIC_STOPPED) have_track = false;
        }
        return;
    }

    follow(dt);
    feedback();

    if (state == MUSIC_PLAYING && player_state() == PLAYER_ENDED) {
        track_match_t m;
        float d = desired();
        if (track_select_step(&idx, d, cur.track, 1, &m) || track_select_step(&idx, 0.0f, cur.track, 1, &m)) {
            if (d <= 0.0f) m.ratio = 1.0f;
            start(&m, true);
        } else {
            state = MUSIC_STOPPED;
        }
        return;
    }
    track_tempo();
}

music_state_t music_state(void) { return state; }
music_mode_t music_mode(void) { return mode; }
int music_target(void) { return target; }
int music_volume(void) { return fx_volume(player_fx()); }
float music_follow_spm(void) { return cad_follow; }
float music_muffle(void) { return fx_muffle(player_fx()); }
const char *music_error(void) { return error; }
const track_index_t *music_index(void) { return &idx; }
uint32_t music_switches(void) { return switches; }

const track_match_t *music_current(void)
{
    return have_track ? &cur : NULL;
}

float music_tempo(void)
{
    return have_track && state != MUSIC_STOPPED ? track_playback_bpm(&cur) : 0.0f;
}
