#include "control.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "music.h"
#include "player.h"

#define BANNER_MS 1500u
#define MANUAL_START  150.0f
#define MANUAL_STEP   10.0f
#define MANUAL_MIN    80.0f
#define MANUAL_MAX    200.0f

static control_in_t in;
static bool sim;
static float sim_spm;
static bool follow_only, manual;
static bool replay_mode, paused;      /* FW_MODE 4: PLAY pauses, holding PLAY swaps recording <-> manual */
static char manual_msg[16];
static uint32_t log_ms, last_log;
static const char *banner;
static uint32_t banner_until;

static void show(const char *msg)
{
    banner = msg;
    banner_until = in.now_ms + BANNER_MS;
}

/* Fixed-point print helpers: newlib-nano printf has no %f by default. */
#define NUM 16

static char *fx1(char *s, float v)
{
    long x = (long)(v * 10.0f + (v >= 0 ? 0.5f : -0.5f));
    snprintf(s, NUM, "%s%ld.%ld", x < 0 ? "-" : "", labs(x) / 10 % 100000, labs(x) % 10);
    return s;
}

static char *fx3(char *s, float v)
{
    long x = (long)(v * 1000.0f + (v >= 0 ? 0.5f : -0.5f));
    snprintf(s, NUM, "%s%ld.%03ld", x < 0 ? "-" : "", labs(x) / 1000 % 10000, labs(x) % 1000);
    return s;
}

void control_init(void)
{
    sim = false;
    follow_only = manual = false;
    replay_mode = paused = false;
    log_ms = 0;
    banner = NULL;
}

void control_follow_only(bool manual_cadence)
{
    follow_only = true;
    manual = manual_cadence;
    music_set_mode(MODE_FOLLOW);
    if (manual) {
        sim = true;
        sim_spm = MANUAL_START;
    }
}

void control_replay_mode(void)
{
    control_follow_only(false);
    replay_mode = true;
    paused = false;
}

bool control_manual(void) { return manual; }
bool control_paused(void) { return paused; }

static void set_manual(float spm)
{
    sim_spm = spm < MANUAL_MIN ? MANUAL_MIN : spm > MANUAL_MAX ? MANUAL_MAX : spm;
    snprintf(manual_msg, sizeof(manual_msg), "CADENCE %d", (int)sim_spm);
    show(manual_msg);
}

/* Next multiple of 10 in direction d: 158 -> 160 (up) or 150 (down), 160 -> 170 or 150. */
static float step_manual(float spm, int d)
{
    return d > 0 ? floorf(spm / MANUAL_STEP) * MANUAL_STEP + MANUAL_STEP
                 : ceilf(spm / MANUAL_STEP) * MANUAL_STEP - MANUAL_STEP;
}

static void set_paused(bool p)
{
    paused = p;
    if (p != (music_state() == MUSIC_PAUSED) && music_state() != MUSIC_STOPPED) music_play_pause();
    if (!manual) control_replay_pause(p);
    show(p ? "PAUSED" : manual ? "MANUAL" : "RECORDING");
}

/* Hold PLAY: recording -> manual at the cadence it was at; manual -> recording from the start. */
static void swap_source(void)
{
    if (!manual) {
        float spm = in.cad_valid ? in.cad_spm : music_follow_spm();
        if (spm <= 0.0f) spm = MANUAL_START;
        manual = true;
        sim = true;
        control_replay_pause(true);
        set_manual(roundf(spm));
    } else {
        manual = false;
        sim = false;
        control_replay_restart();
        show("RECORDING");
    }
    if (paused) {                        /* the swap also resumes the music */
        paused = false;
        if (music_state() == MUSIC_PAUSED) music_play_pause();
    }
}

bool control_sim_cadence(float *spm)
{
    if (sim && spm) *spm = sim_spm;
    return sim;
}

void control_update(const control_in_t *i)
{
    in = *i;
    if (sim) music_set_cadence(sim_spm, sim_spm > 0.0f);
    else music_set_cadence(in.cad_spm, in.cad_valid);
    if (follow_only && music_state() == MUSIC_STOPPED && !music_error()) music_play_pause();

    if (banner && (int32_t)(in.now_ms - banner_until) >= 0) banner = NULL;
    if (log_ms && in.now_ms - last_log >= log_ms) {
        char line[200];
        last_log = in.now_ms;
        control_status_line(line, sizeof(line));
        printf("%s\r\n", line);
    }
}

static void toggle_mode(void)
{
    bool target = music_mode() == MODE_FOLLOW;
    music_set_mode(target ? MODE_TARGET : MODE_FOLLOW);
    show(target ? "TARGET MODE" : "FOLLOW MODE");
}

/* PLAY: play/pause, hold 2 s for mode (unused in follow-only).  UP/DOWN: volume.
   LEFT/RIGHT: manual cadence, else target cadence in Target mode, else previous/next track. */
void control_button(const btn_event_t *ev)
{
    bool repeat = ev->type == EV_REPEAT;
    switch (ev->btn) {
    case BTN_PLAY:
        if (replay_mode) {
            if (ev->type == EV_PRESS) set_paused(!paused);
            else if (ev->type == EV_LONG) swap_source();
            break;
        }
        if (follow_only) break;
        if (ev->type == EV_LONG) toggle_mode();
        else if (ev->type == EV_PRESS) music_play_pause();
        break;
    case BTN_UP:
        music_volume_step(1);
        break;
    case BTN_DOWN:
        music_volume_step(-1);
        break;
    case BTN_RIGHT:
    case BTN_LEFT: {
        int d = ev->btn == BTN_RIGHT ? 1 : -1;
        if (manual) {
            if (!repeat) set_manual(step_manual(sim_spm, d));
        } else if (music_mode() == MODE_TARGET) music_set_target(music_target() + d);
        else if (!repeat && d > 0) music_next();
        else if (!repeat) music_prev();
        break;
    }
    }
}

void control_status_line(char *buf, size_t n)
{
    char a[NUM], b[NUM], c[NUM], d[NUM], e[NUM], f[NUM], g[NUM], h[NUM], k[NUM];
    const track_match_t *m = music_current();
    float tempo = music_tempo();
    float cad = sim ? sim_spm : in.cad_spm;
    bool valid = sim ? sim_spm > 0.0f : in.cad_valid;
    float follow = music_mode() == MODE_TARGET ? (float)music_target() : music_follow_spm();
    float want = music_mode() == MODE_TARGET ? (float)music_target() : valid ? cad : follow;
    const player_load_t *ld = player_load();

    snprintf(buf, n,
             "t=%s mode=%s cad=%s valid=%d src=%s follow=%s trk=%s trk_bpm=%s mult=%s ratio=%s tempo=%s "
             "err=%s lpf=%d vol=%d und=%lu sw=%lu fill_ms=%s bat=%d",
             fx1(a, in.now_ms / 1000.0f), music_mode() == MODE_TARGET ? "target" : "follow", fx1(b, valid ? cad : 0.0f),
             valid, sim ? "uart" : "imu", fx1(c, follow), m ? m->track->file : "-", fx1(d, m ? m->track->bpm : 0.0f),
             fx1(e, m ? m->multiplier : 0.0f), fx3(f, m ? m->ratio : 0.0f), fx1(g, tempo),
             fx1(h, tempo > 0.0f && want > 0.0f ? tempo - want : 0.0f), (int)fx_cutoff(player_fx()), music_volume(),
             (unsigned long)player_underruns(), (unsigned long)music_switches(),
             fx1(k, ld->max_cycles / 84000.0f), in.bat_mv);
}

static void help(void)
{
    printf("commands:\r\n"
           "  stat              one status line\r\n"
           "  log <ms>          status every <ms>, 0 = off\r\n"
           "  cad <spm>|off     simulate the cadence (verification), off = use the IMU\r\n"
           "  mode follow|target\r\n"
           "  target <140-190>\r\n"
           "  vol <0-15>\r\n"
           "  play | pause | next | prev\r\n"
           "  imu               sensor and cadence detector details\r\n"
           "  reset             clear underrun, switch and load counters\r\n");
}

void control_command(const char *line)
{
    char cmd[16] = "", arg[16] = "";
    sscanf(line, "%15s %15s", cmd, arg);
    int v = atoi(arg);
    bool ok = true;

    if (!strcmp(cmd, "help") || !strcmp(cmd, "?")) {
        help();
        return;
    } else if (!strcmp(cmd, "stat")) {
        char s[200];
        control_status_line(s, sizeof(s));
        printf("%s\r\n", s);
        return;
    } else if (!strcmp(cmd, "log")) {
        log_ms = v > 0 ? (uint32_t)(v < 50 ? 50 : v) : 0;
        last_log = in.now_ms - log_ms;
    } else if (!strcmp(cmd, "cad")) {
        if (!strcmp(arg, "off")) {
            sim = false;
        } else if (arg[0] && atof(arg) >= 0.0) {
            sim = true;
            sim_spm = (float)atof(arg);
        } else {
            ok = false;
        }
    } else if (!strcmp(cmd, "mode")) {
        if (!strcmp(arg, "follow")) music_set_mode(MODE_FOLLOW);
        else if (!strcmp(arg, "target")) music_set_mode(MODE_TARGET);
        else ok = false;
    } else if (!strcmp(cmd, "target")) {
        ok = v >= MUSIC_TARGET_MIN && v <= MUSIC_TARGET_MAX;
        if (ok) music_set_target(v);
    } else if (!strcmp(cmd, "vol")) {
        ok = arg[0] && v >= 0 && v <= 15;
        if (ok) music_set_volume(v);
    } else if (!strcmp(cmd, "play")) {
        if (music_state() != MUSIC_PLAYING) music_play_pause();
    } else if (!strcmp(cmd, "pause")) {
        if (music_state() == MUSIC_PLAYING) music_play_pause();
    } else if (!strcmp(cmd, "next")) {
        music_next();
    } else if (!strcmp(cmd, "prev")) {
        music_prev();
    } else if (!strcmp(cmd, "imu")) {
        control_print_imu();
        return;
    } else if (!strcmp(cmd, "reset")) {
        player_reset_stats();
    } else {
        printf("unknown command, try help\r\n");
        return;
    }
    printf(ok ? "ok\r\n" : "bad value, try help\r\n");
}

void control_ui(ui_state_t *u)
{
    const track_match_t *m = music_current();
    memset(u, 0, sizeof(*u));
    u->target_mode = music_mode() == MODE_TARGET;
    u->target = music_target();
    u->cad_sim = sim;
    u->cad_valid = sim ? sim_spm > 0.0f : in.cad_valid;
    u->cad = sim ? sim_spm : in.cad_spm;
    u->cad_status = in.cad_status;
    u->tempo = music_tempo();
    u->ratio = m ? m->ratio : 1.0f;
    u->title = m ? (m->track->title[0] ? m->track->title : m->track->file) : "";
    u->play = music_state() == MUSIC_PLAYING ? 1 : music_state() == MUSIC_PAUSED ? 2 : 0;
    u->volume = music_volume();
    u->battery = in.bat_mv > 2500 ? in.bat_pct : -1;
    u->muffle = music_muffle();
    if (m) {
        u->pos_s = player_position_s();
        u->dur_s = player_duration_s();
    }
    u->error = music_error();
    u->banner = banner;
}
