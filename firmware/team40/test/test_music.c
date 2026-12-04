/* Host simulation of the playback side: control + music + player + WSOLA + effects running against a
   fake SD card and a fake I2S DMA, checked the way the design document's verification tables do it. */
#include <math.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "control.h"
#include "fatfs.h"
#include "main.h"
#include "music.h"
#include "player.h"
#include "test.h"
#include "replay.h"
#include "cadence.h"

#define SR       44100
#define HALF     PLAYER_HALF_FRAMES
#define HALF_MS  (1000.0 * HALF / SR)

/* ---- fake board ---- */

GPIO_TypeDef sim_gpioa, sim_gpiob, sim_gpioc;
FATFS SDFatFS;
char SDPath[4] = "0:/";
static bool card_in = true, amp_on;
static int16_t *dma;
static uint16_t dma_n;

void sim_imu_cs(bool selected);

void HAL_GPIO_WritePin(GPIO_TypeDef *port, uint32_t pin, GPIO_PinState s)
{
    if (port == AMP_EN_GPIO_Port && pin == AMP_EN_Pin) amp_on = s == GPIO_PIN_SET;
    if (port == IMU_CS_GPIO_Port && pin == IMU_CS_Pin) sim_imu_cs(s == GPIO_PIN_RESET);
}

GPIO_PinState HAL_GPIO_ReadPin(GPIO_TypeDef *port, uint32_t pin)
{
    (void)port; (void)pin;
    return card_in ? GPIO_PIN_RESET : GPIO_PIN_SET;
}

HAL_StatusTypeDef HAL_I2S_Transmit_DMA(I2S_HandleTypeDef *h, uint16_t *buf, uint16_t n)
{
    (void)h;
    dma = (int16_t *)buf;
    dma_n = n;
    return HAL_OK;
}

I2S_HandleTypeDef hi2s2;

void control_print_imu(void) {}

/* ---- fake SD card: INDEX.CSV plus synthesized drum-loop WAVs ---- */

typedef struct { const char *file; float bpm; float seconds; const char *title; } fake_track_t;
static const fake_track_t lib[] = {
    { "TRK001.WAV", 150.0f, 40.0f, "Steady One" },
    { "TRK002.WAV", 165.0f, 40.0f, "Middle Ground" },
    { "TRK003.WAV", 172.0f, 12.0f, "Short Track" },
    { "TRK004.WAV", 185.0f, 40.0f, "Fast Lane" },
    { "TRK005.WAV", 90.0f, 40.0f, "Half Time" },
};
#define N_LIB (int)(sizeof(lib) / sizeof(lib[0]))
static char index_csv[1024];
static int opens[N_LIB];

static uint32_t hash(uint32_t x)
{
    x ^= x >> 16; x *= 0x7feb352d; x ^= x >> 15; x *= 0x846ca68b; x ^= x >> 16;
    return x;
}

static void frame(const fake_track_t *t, uint32_t i, int16_t *lr)
{
    float period = 60.0f * SR / t->bpm;
    float ph = fmodf((float)i, period) / SR;
    float n = (float)(int32_t)hash(i) / 2147483648.0f;
    float v = 2000.0f * sinf(6.2831853f * 220.0f * i / SR) + 1500.0f * sinf(6.2831853f * 6000.0f * i / SR) +
              14000.0f * expf(-ph * 60.0f) * n;
    lr[0] = (int16_t)v;
    lr[1] = (int16_t)(0.8f * v);
}

static uint32_t wav_size(const fake_track_t *t)
{
    return 44 + (uint32_t)(t->seconds * SR) * 4;
}

static void put32(uint8_t *p, uint32_t v) { for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> (8 * i)); }

static uint8_t wav_byte_header(const fake_track_t *t, uint32_t pos)
{
    uint8_t h[44] = { 0 };
    uint32_t data = wav_size(t) - 44;
    memcpy(h, "RIFF", 4); put32(h + 4, 36 + data); memcpy(h + 8, "WAVEfmt ", 8);
    put32(h + 16, 16); h[20] = 1; h[22] = 2; put32(h + 24, SR); put32(h + 28, SR * 4); h[32] = 4; h[34] = 16;
    memcpy(h + 36, "data", 4); put32(h + 40, data);
    return h[pos];
}

FRESULT f_mount(FATFS *fs, const char *path, uint8_t opt)
{
    (void)fs; (void)path; (void)opt;
    return card_in ? FR_OK : FR_NOT_READY;
}

static uint8_t *imu_bin;          /* IMU.BIN served by the fake card when set */
static uint32_t imu_bin_len;

/* control.c hooks for FW_MODE 4, as app.c implements them. */
static cadence_t *hook_cad;
static uint32_t hook_now;
void control_replay_pause(bool pause) { if (pause) replay_pause(hook_now); else replay_resume(hook_now); }
void control_replay_restart(void) { replay_restart(hook_now); if (hook_cad) cadence_reset(hook_cad); }

static void make_imu_bin(int secs, float spm)
{
    int n = secs * (int)REPLAY_HZ;
    imu_bin_len = (uint32_t)n * 6u;
    imu_bin = realloc(imu_bin, imu_bin_len);
    for (int i = 0; i < n; i++) {
        float a[3];
        runner_sample((float)REPLAY_HZ, spm, a);
        for (int k = 0; k < 3; k++) {
            int16_t v = (int16_t)lroundf(a[k] * 2048.0f);
            imu_bin[6 * i + 2 * k] = (uint8_t)(v & 0xFF);
            imu_bin[6 * i + 2 * k + 1] = (uint8_t)((uint16_t)v >> 8);
        }
    }
}

FRESULT f_open(FIL *fp, const char *path, uint8_t mode)
{
    (void)mode;
    if (!card_in) return FR_NOT_READY;
    fp->pos = 0;
    if (!strcmp(path, "IMU.BIN")) {
        if (!imu_bin) return FR_NO_FILE;
        fp->id = -2;
        fp->size = imu_bin_len;
        return FR_OK;
    }
    if (!strcmp(path, "INDEX.CSV")) {
        fp->id = -1;
        fp->size = (uint32_t)strlen(index_csv);
        return FR_OK;
    }
    for (int i = 0; i < N_LIB; i++)
        if (!strcmp(path, lib[i].file)) {
            fp->id = i;
            fp->size = wav_size(&lib[i]);
            opens[i]++;
            return FR_OK;
        }
    return FR_NO_FILE;
}

FRESULT f_read(FIL *fp, void *buf, UINT btr, UINT *br)
{
    uint8_t *out = buf;
    if (!card_in) return FR_DISK_ERR;
    UINT n = 0;
    while (n < btr && fp->pos < fp->size) {
        if (fp->id == -2) {
            out[n++] = imu_bin[fp->pos++];
        } else if (fp->id < 0) {
            out[n++] = (uint8_t)index_csv[fp->pos++];
        } else if (fp->pos < 44) {
            out[n++] = wav_byte_header(&lib[fp->id], fp->pos++);
        } else {
            uint32_t off = fp->pos - 44, fi = off / 4;
            int16_t lr[2];
            frame(&lib[fp->id], fi, lr);
            out[n++] = ((uint8_t *)lr)[off % 4];
            fp->pos++;
        }
    }
    *br = n;
    return FR_OK;
}

FRESULT f_lseek(FIL *fp, uint32_t ofs) { fp->pos = ofs; return FR_OK; }
FRESULT f_close(FIL *fp) { (void)fp; return FR_OK; }
FRESULT f_stat(const char *path, FILINFO *fno) { (void)fno; return !strcmp(path, "INDEX.CSV") ? FR_OK : FR_NO_FILE; }

/* ---- simulation loop ---- */

static double now_ms;
static int which_half;
static int16_t *rec;
static size_t rec_n, rec_cap;
static bool skip_refill;
static float sim_cadence;    /* fed as the IMU cadence when > 0 */

static void record(const int16_t *p)
{
    if (rec_n + HALF > rec_cap) {
        rec_cap = rec_cap ? rec_cap * 2 : 1 << 20;
        rec = realloc(rec, rec_cap * 2 * sizeof(int16_t));
    }
    memcpy(&rec[rec_n * 2], p, HALF * 2 * sizeof(int16_t));
    rec_n += HALF;
}

/* One DMA half: the hardware finishes a half, starts the other, and the main loop runs. */
static void step(void)
{
    if (which_half == 0) {
        HAL_I2S_TxHalfCpltCallback(&hi2s2);
        record(dma + dma_n / 2);
    } else {
        HAL_I2S_TxCpltCallback(&hi2s2);
        record(dma);
    }
    which_half ^= 1;
    now_ms += HALF_MS;
    if (skip_refill) return;
    for (int k = 0; k < 2; k++) {
        control_in_t in = { (uint32_t)now_ms, sim_cadence, sim_cadence > 0.0f, sim_cadence > 0.0f ? "ok" : "still", 3900, 70 };
        control_update(&in);
        music_task((uint32_t)now_ms);
    }
}

static void run_s(double s)
{
    int n = (int)(s * 1000.0 / HALF_MS + 0.5);
    for (int i = 0; i < n; i++) step();
}

static float tempo_now(void) { return music_tempo(); }

/* Beat rate of the last `seconds` of output, by onset detection on the noise bursts. */
static float measured_bpm(double seconds)
{
    size_t n = (size_t)(seconds * SR);
    if (n > rec_n) n = rec_n;
    const int16_t *x = &rec[(rec_n - n) * 2];
    const int win = 64;
    float prev = 0.0f, first = -1.0f, last = 0.0f, peak = 0.0f;
    for (size_t i = 0; i + win < n; i += win) {
        float e = 0.0f;
        for (int k = 0; k < win; k++) e += fabsf((float)x[2 * (i + k)]);
        if (e / win > peak) peak = e / win;
    }
    int beats = 0;
    size_t hold = 0;
    for (size_t i = 0; i + win < n; i += win) {
        float e = 0.0f;
        for (int k = 0; k < win; k++) e += fabsf((float)x[2 * (i + k)]);
        e /= win;
        float th = 0.45f * peak;
        if (i >= hold && e > th && prev <= th) {
            if (first < 0.0f) first = (float)i;
            last = (float)i;
            beats++;
            hold = i + SR / 5;
        }
        prev = e;
    }
    return beats > 2 ? 60.0f * SR * (beats - 1) / (last - first) : 0.0f;
}

/* Share of output energy above ~3 kHz over the last `seconds`, from the first difference. */
static float brightness(double seconds)
{
    size_t n = (size_t)(seconds * SR);
    if (n > rec_n) n = rec_n;
    const int16_t *x = &rec[(rec_n - n) * 2];
    double e = 0, d = 0;
    for (size_t i = 1; i < n; i++) {
        double a = x[2 * i], b = x[2 * i - 2];
        e += a * a;
        d += (a - b) * (a - b);
    }
    return e > 0 ? (float)(d / e) : 0.0f;
}

static float peak_level(double seconds)
{
    size_t n = (size_t)(seconds * SR);
    if (n > rec_n) n = rec_n;
    int m = 0;
    for (size_t i = (rec_n - n) * 2; i < rec_n * 2; i++) if (abs(rec[i]) > m) m = abs(rec[i]);
    return (float)m;
}

static void cmd(const char *c)
{
    printf("  > %s\n", c);
    control_command(c);
}

static void boot(void)
{
    char *p = index_csv;
    p += sprintf(p, "file,bpm,confidence,first_beat_s,duration_s,title\n");
    for (int i = 0; i < N_LIB; i++)
        p += sprintf(p, "%s,%.1f,3.0,0.0,%.1f,%s\n", lib[i].file, lib[i].bpm, lib[i].seconds, lib[i].title);
    now_ms = 0;
    rec_n = 0;
    CHECK(music_init(), "music_init: %s", music_error() ? music_error() : "?");
    CHECK(music_index()->count == N_LIB, "%d tracks loaded", music_index()->count);
    control_init();
}

/* HLR 2: fixed cadences over UART, playback within 1 BPM of cadence (or half/double). */
static void test_fixed_cadence(void)
{
    const char *cads[] = { "cad 150", "cad 170", "cad 190" };
    const float spm[] = { 150, 170, 190 };
    cmd("play");
    for (int i = 0; i < 3; i++) {
        cmd(cads[i]);
        run_s(14.0);
        const track_match_t *m = music_current();
        float logged = tempo_now();
        float heard = measured_bpm(10.0);
        float beat = m ? heard * m->multiplier : 0.0f;     /* the beat the runner steps to */
        CHECK(fabsf(logged - spm[i]) <= 1.0f, "%.0f spm: logged tempo %.2f", spm[i], logged);
        CHECK(fabsf(beat - spm[i]) <= 1.0f, "%.0f spm: output beats at %.2f BPM (x%.1f)", spm[i], heard, m ? m->multiplier : 0);
        CHECK(m && m->ratio >= 0.90f && m->ratio <= 1.10f, "ratio %.3f", m ? m->ratio : 0);
        printf("  %.0f spm -> %s (%.0f BPM x%.1f) ratio %.3f, logged %.2f, heard %.2f BPM\n", spm[i],
               m ? m->track->file : "-", m ? m->track->bpm : 0, m ? m->multiplier : 0, m ? m->ratio : 0, logged, heard);
    }
}

/* Tempo converges within 10 s of a 160 -> 175 spm step. */
static void test_convergence(void)
{
    cmd("cad 160");
    run_s(6.0);
    cmd("cad 175");
    double t0 = now_ms, settled = -1;
    for (int i = 0; i < (int)(15000 / HALF_MS); i++) {
        step();
        bool in = fabsf(tempo_now() - 175.0f) <= 1.0f;
        if (in && settled < 0) settled = now_ms - t0;
        if (!in) settled = -1;
    }
    CHECK(settled >= 0 && settled <= 10000, "160 -> 175 spm settled after %.0f ms", settled);
    printf("  160 -> 175 spm: tempo within 1 BPM after %.1f s\n", settled / 1000);
}

/* Sweep 140 -> 190 spm: ratio stays in 0.90-1.10, tracks change when needed. */
static void test_sweep(void)
{
    cmd("cad off");             /* sweep through the IMU path so the UART stays quiet */
    sim_cadence = 140.0f;
    run_s(4.0);
    uint32_t sw0 = music_switches();
    float rmin = 9, rmax = 0, worst = 0;
    const track_t *last = NULL;
    int changes = 0;
    for (float c = 140.0f; c <= 190.0f; c += 0.25f) {
        sim_cadence = c;
        run_s(0.25);
        const track_match_t *m = music_current();
        if (!m) continue;
        if (m->ratio < rmin) rmin = m->ratio;
        if (m->ratio > rmax) rmax = m->ratio;
        if (m->track != last) { changes++; last = m->track; }
        float e = fabsf(tempo_now() - music_follow_spm());
        if (e > worst) worst = e;
    }
    CHECK(rmin >= 0.90f && rmax <= 1.10f, "ratio range %.3f-%.3f", rmin, rmax);
    CHECK(music_switches() > sw0, "tracks switched during the sweep");
    CHECK(worst <= 0.1f, "tempo vs followed cadence off by %.3f", worst);
    printf("  sweep 140-190: ratio %.3f-%.3f, %u automatic switches, %d different tracks\n", rmin, rmax,
           (unsigned)(music_switches() - sw0), changes);
    sim_cadence = 0.0f;
}

static void test_target_mode(void)
{
    cmd("mode target");
    cmd("target 170");
    cmd("cad 171");
    run_s(5.0);
    float clear = brightness(2.0);
    CHECK(fx_cutoff(player_fx()) >= FX_LPF_OFF_HZ, "within 3 spm: no filter (%.0f Hz)", fx_cutoff(player_fx()));
    CHECK(fabsf(tempo_now() - 170.0f) <= 1.0f, "target mode holds 170 BPM, at %.2f", tempo_now());

    cmd("cad 179");
    run_s(6.0);
    float mid = brightness(2.0), fc_mid = fx_cutoff(player_fx());
    cmd("cad 186");
    run_s(6.0);
    float full = brightness(2.0), fc_full = fx_cutoff(player_fx());
    CHECK(fc_mid < 3000.0f && fc_mid > 500.0f, "9 spm off: cutoff %.0f Hz", fc_mid);
    CHECK(fabsf(fc_full - FX_LPF_MIN_HZ) < 1.0f, "16 spm off: strongest (%.0f Hz)", fc_full);
    CHECK(clear > mid && mid > full, "muffling grows: %.4f > %.4f > %.4f", clear, mid, full);
    CHECK(fabsf(tempo_now() - 170.0f) <= 1.0f, "tempo stays at target while off pace: %.2f", tempo_now());

    cmd("cad 161");
    run_s(6.0);
    CHECK(fabsf(fx_cutoff(player_fx()) - fc_mid) < 1.0f, "9 spm slow is muffled like 9 spm fast (%.0f Hz)", fx_cutoff(player_fx()));
    cmd("cad 170");
    run_s(1.0);
    CHECK(fx_cutoff(player_fx()) < FX_LPF_OFF_HZ, "clears gradually, not instantly");
    run_s(6.0);
    CHECK(fx_cutoff(player_fx()) >= FX_LPF_OFF_HZ, "back on pace: clear (%.0f Hz)", fx_cutoff(player_fx()));
    printf("  target 170: brightness %.4f on pace, %.4f at +9 (%.0f Hz), %.4f at +16 (%.0f Hz)\n", clear, mid, fc_mid,
           full, fc_full);
    cmd("mode follow");
}

static void test_volume(void)
{
    cmd("vol 15");
    run_s(2.5);
    float loud = peak_level(2.0);
    cmd("vol 10");
    run_s(2.5);
    float mid = peak_level(2.0);
    cmd("vol 0");
    run_s(2.5);
    float quiet = peak_level(2.0);
    CHECK(quiet == 0.0f, "volume 0 is silent (%.0f)", quiet);
    CHECK(fabsf(20.0f * log10f(mid / loud) + 15.0f) < 1.5f, "volume 10 is -15 dB: %.1f dB", 20.0f * log10f(mid / loud));
    cmd("vol 16");
    CHECK(music_volume() == 0, "out-of-range volume rejected");
    cmd("vol 10");
}

static void test_buttons(void)
{
    btn_event_t e;
    const track_t *before = music_current()->track;

    e = (btn_event_t){ BTN_RIGHT, EV_PRESS };
    control_button(&e);
    run_s(0.5);
    const track_t *after = music_current()->track;
    CHECK(after != before, "RIGHT in Follow mode skips to the next track");
    e = (btn_event_t){ BTN_LEFT, EV_PRESS };
    control_button(&e);
    run_s(0.5);
    CHECK(music_current()->track == before, "LEFT goes back to the last track");
    e = (btn_event_t){ BTN_RIGHT, EV_REPEAT };
    control_button(&e);
    CHECK(music_current()->track == before, "held arrow doesn't skip tracks repeatedly");

    int v = music_volume();
    e = (btn_event_t){ BTN_UP, EV_PRESS };
    control_button(&e);
    CHECK(music_volume() == v + 1, "UP raises volume");
    e = (btn_event_t){ BTN_DOWN, EV_PRESS };
    control_button(&e);
    control_button(&e);
    CHECK(music_volume() == v - 1, "DOWN lowers volume");
    music_set_volume(v);

    e = (btn_event_t){ BTN_PLAY, EV_LONG };
    control_button(&e);
    CHECK(music_mode() == MODE_TARGET, "hold PLAY: Target mode");
    music_set_target(170);
    e = (btn_event_t){ BTN_RIGHT, EV_PRESS };
    for (int i = 0; i < 30; i++) {
        control_button(&e);
        e.type = EV_REPEAT;
    }
    CHECK(music_target() == 190, "target tops out at 190, got %d", music_target());
    e = (btn_event_t){ BTN_LEFT, EV_REPEAT };
    for (int i = 0; i < 60; i++) control_button(&e);
    CHECK(music_target() == 140, "target bottoms out at 140, got %d", music_target());

    run_s(0.5);
    const track_t *t = music_current()->track;
    e = (btn_event_t){ BTN_PLAY, EV_PRESS };
    control_button(&e);
    run_s(1.0);
    CHECK(music_state() == MUSIC_PAUSED && peak_level(0.5) == 0.0f, "PLAY pauses, output silent");
    control_button(&e);
    run_s(0.5);
    CHECK(music_state() == MUSIC_PLAYING && music_current()->track == t && music_mode() == MODE_TARGET,
          "resume keeps track and mode");
    e = (btn_event_t){ BTN_PLAY, EV_LONG };
    control_button(&e);
    CHECK(music_mode() == MODE_FOLLOW, "hold PLAY again: Follow mode");
}

static void test_track_end(void)
{
    /* TRK003 is 12 s long: let it finish and check playback moves on with no gap in state. */
    cmd("cad 172");
    run_s(1.0);
    while (music_current() && strcmp(music_current()->track->file, "TRK003.WAV")) {
        cmd("next");
        run_s(0.2);
    }
    CHECK(music_current() && !strcmp(music_current()->track->file, "TRK003.WAV"), "found TRK003");
    run_s(15.0);
    CHECK(music_state() == MUSIC_PLAYING && strcmp(music_current()->track->file, "TRK003.WAV"),
          "after the track ends the next one plays (%s)", music_current() ? music_current()->track->file : "-");
}

static void test_underruns(void)
{
    cmd("reset");
    run_s(20.0);
    CHECK(player_underruns() == 0, "no underruns when the loop keeps up: %u", (unsigned)player_underruns());
    skip_refill = true;
    step();
    step();
    step();
    skip_refill = false;
    run_s(0.5);
    CHECK(player_underruns() >= 1, "a missed refill is counted: %u", (unsigned)player_underruns());
    cmd("reset");
}

static void test_imu_cadence_route(void)
{
    /* With the UART override off the IMU cadence drives Follow mode, and an invalid IMU cadence holds tempo. */
    cmd("cad off");
    sim_cadence = 168.0f;
    run_s(6.0);
    CHECK(fabsf(tempo_now() - 168.0f) <= 1.0f, "IMU cadence followed: %.2f", tempo_now());
    sim_cadence = 0.0f;
    run_s(3.0);
    CHECK(fabsf(tempo_now() - 168.0f) <= 1.0f, "invalid cadence holds the last tempo: %.2f", tempo_now());
}

static void test_no_card(void)
{
    card_in = false;
    player_stop();
    CHECK(!music_init(), "no card: init fails");
    CHECK(music_error() && !strcmp(music_error(), "NO SD CARD"), "error '%s'", music_error() ? music_error() : "");
    control_command("play");
    run_s(1.0);
    CHECK(music_state() == MUSIC_STOPPED, "nothing plays without a card");
    card_in = true;
    run_s(3.0);
    CHECK(music_error() == NULL, "card inserted: library reloads");
    control_command("play");
    run_s(2.0);
    CHECK(music_state() == MUSIC_PLAYING && peak_level(1.0) > 0.0f, "and plays again");
}

/* Board builds FW_MODE 0 and 2: Follow mode only, music starts by itself, PLAY does nothing. */
static void restart_follow_only(bool manual)
{
    player_stop();
    music_init();
    control_init();
    control_follow_only(manual);
}

static void test_follow_only(void)
{
    btn_event_t e;
    float spm;

    sim_cadence = 0.0f;
    restart_follow_only(true);
    run_s(1.0);
    CHECK(music_state() == MUSIC_PLAYING && peak_level(0.5) > 0.0f, "manual: music starts by itself");
    CHECK(control_sim_cadence(&spm) && spm == 150.0f, "manual: cadence starts at 150");
    run_s(8.0);
    CHECK(fabsf(tempo_now() - 150.0f) <= 1.0f, "manual 150: tempo %.2f", tempo_now());

    e = (btn_event_t){ BTN_PLAY, EV_PRESS };
    control_button(&e);
    e.type = EV_LONG;
    control_button(&e);
    run_s(0.5);
    CHECK(music_state() == MUSIC_PLAYING && music_mode() == MODE_FOLLOW, "PLAY ignored: still playing in Follow mode");

    e = (btn_event_t){ BTN_RIGHT, EV_PRESS };
    control_button(&e);
    control_button(&e);
    e.type = EV_REPEAT;
    control_button(&e);
    CHECK(control_sim_cadence(&spm) && spm == 170.0f, "RIGHT x2 -> 170, held arrow doesn't repeat: %.0f", spm);
    uint32_t sw = music_switches();
    run_s(10.0);
    CHECK(fabsf(tempo_now() - 170.0f) <= 1.0f, "manual 170: tempo %.2f", tempo_now());
    printf("  manual 150 -> 170: %s at %.1f BPM, %lu switch(es)\n", music_current()->track->file, tempo_now(),
           (unsigned long)(music_switches() - sw));

    e = (btn_event_t){ BTN_LEFT, EV_PRESS };
    for (int i = 0; i < 20; i++) control_button(&e);
    CHECK(control_sim_cadence(&spm) && spm == 80.0f, "LEFT bottoms out at 80: %.0f", spm);
    e = (btn_event_t){ BTN_RIGHT, EV_PRESS };
    for (int i = 0; i < 20; i++) control_button(&e);
    CHECK(control_sim_cadence(&spm) && spm == 200.0f, "RIGHT tops out at 200: %.0f", spm);
    run_s(12.0);
    CHECK(fabsf(tempo_now() - 200.0f) <= 1.0f, "manual 200: tempo %.2f", tempo_now());

    /* FW_MODE 0: the IMU cadence drives it, still starting by itself. */
    sim_cadence = 168.0f;
    restart_follow_only(false);
    CHECK(!control_sim_cadence(NULL), "IMU mode: no simulated cadence");
    run_s(8.0);
    CHECK(music_state() == MUSIC_PLAYING && fabsf(tempo_now() - 168.0f) <= 1.0f, "IMU mode: starts and follows 168: %.2f",
          tempo_now());

    /* Card missing at power-up: starts on its own once the card is in. */
    card_in = false;
    restart_follow_only(true);
    run_s(1.0);
    CHECK(music_state() == MUSIC_STOPPED, "no card: nothing plays");
    card_in = true;
    run_s(3.0);
    CHECK(music_state() == MUSIC_PLAYING && peak_level(0.5) > 0.0f, "card inserted: starts by itself");
    sim_cadence = 0.0f;
    control_init();
}

/* FW_MODE 4: recorded samples from IMU.BIN drive the cadence detector at 200 Hz, looping at the end. */
static void test_replay(void)
{
    const int secs = 30;
    make_imu_bin(secs, 170.0f);

    static cadence_t c;
    cadence_init(&c, CAD_FS_NOMINAL);
    uint32_t t = 1000;
    CHECK(replay_open(t), "replay opens IMU.BIN");
    CHECK(fabsf(replay_len_s() - (float)secs) < 0.01f, "length %.1f s", replay_len_s());
    int checks = 0, bad = 0;
    float max_pos = 0.0f;
    bool wrapped = false;
    for (uint32_t end = t + 45000; t < end; t += 20) {
        replay_poll(&c, t);
        if (replay_pos_s() > max_pos) max_pos = replay_pos_s();
        if (max_pos > 29.0f && replay_pos_s() < 2.0f) wrapped = true;
        if (t % 250 == 0) {
            cadence_update(&c, t, replay_last_ms());
            if (t > 1000 + 8000 && (t < 1000 + 29000 || t > 1000 + 36000)) {   /* skip the window across the loop point */
                checks++;
                if (!cadence_valid(&c) || fabsf(cadence_spm(&c) - 170.0f) > 1.0f) bad++;
            }
        }
    }
    CHECK(bad == 0, "replayed 170 spm: %d of %d updates off by >1 spm", bad, checks);
    CHECK(wrapped, "replay loops at the end of the file");

    card_in = false;                     /* card pulled: buffered samples run out, reads fail, detector times out */
    for (uint32_t end = t + 1500; t < end; t += 20) replay_poll(&c, t);
    cadence_update(&c, t, replay_last_ms());
    CHECK(!replay_ok() && !cadence_valid(&c), "card removed: replay stops, cadence invalid");
    card_in = true;
    free(imu_bin);
    imu_bin = NULL;
    CHECK(!replay_open(t), "no IMU.BIN: replay_open fails");
    printf("replay: IMU.BIN at 170 spm through the detector, %d checks, loops at %.0f s\n", checks, replay_len_s());
}

/* FW_MODE 4 controls: PLAY pauses and resumes in place, hold PLAY swaps to manual at the current cadence
   (LEFT/RIGHT to the next multiple of 10) and back to the recording from its start. */
static void rep_run(cadence_t *c, uint32_t *t, uint32_t ms)
{
    for (uint32_t end = *t + ms; *t < end;) {
        *t += 20;
        hook_now = *t;
        replay_poll(c, *t);
        if (*t % 250 == 0 && !replay_paused()) cadence_update(c, *t, replay_last_ms());
        control_in_t in = { *t, cadence_spm(c), cadence_valid(c), cadence_status_str(c->status), 3900, 70 };
        control_update(&in);
        music_task(*t);
    }
}

static void press(int btn, btn_ev_type_t type)
{
    btn_event_t e = { (uint8_t)btn, (uint8_t)type };
    control_button(&e);
}

static void test_replay_controls(void)
{
    static cadence_t c;
    make_imu_bin(30, 158.0f);
    player_stop();
    music_init();
    control_init();
    control_replay_mode();
    cadence_init(&c, CAD_FS_NOMINAL);
    hook_cad = &c;
    uint32_t t = 500000;
    hook_now = t;
    CHECK(replay_open(t), "IMU.BIN opens");
    rep_run(&c, &t, 9000);
    CHECK(cadence_valid(&c) && fabsf(cadence_spm(&c) - 158.0f) <= 1.0f, "recording: %.1f spm", cadence_spm(&c));
    CHECK(music_state() == MUSIC_PLAYING, "music playing");

    press(BTN_PLAY, EV_PRESS);
    float held = replay_pos_s();
    rep_run(&c, &t, 3000);
    CHECK(control_paused() && music_state() == MUSIC_PAUSED && replay_paused(), "PLAY pauses music and recording");
    CHECK(fabsf(replay_pos_s() - held) < 0.05f, "recording holds its place while paused: %.2f -> %.2f", held,
          replay_pos_s());
    press(BTN_PLAY, EV_PRESS);
    rep_run(&c, &t, 1000);
    CHECK(!control_paused() && music_state() == MUSIC_PLAYING, "PLAY resumes");
    CHECK(fabsf(replay_pos_s() - (held + 1.0f)) < 0.1f, "continues from the same point: %.2f -> %.2f", held,
          replay_pos_s());
    CHECK(cadence_valid(&c), "cadence stays valid across the pause");

    press(BTN_PLAY, EV_LONG);
    float spm = 0.0f;
    CHECK(control_manual() && control_sim_cadence(&spm) && fabsf(spm - 158.0f) <= 1.0f && spm == roundf(spm),
          "hold PLAY: manual at the current cadence, %.0f spm", spm);
    float in_rec = replay_pos_s();
    rep_run(&c, &t, 2000);
    CHECK(fabsf(replay_pos_s() - in_rec) < 0.05f, "recording stops while manual");
    press(BTN_RIGHT, EV_PRESS);
    control_sim_cadence(&spm);
    float up1 = spm;
    press(BTN_RIGHT, EV_PRESS);
    control_sim_cadence(&spm);
    float up2 = spm;
    press(BTN_LEFT, EV_PRESS);
    control_sim_cadence(&spm);
    CHECK(up1 == 160.0f && up2 == 170.0f && spm == 160.0f, "RIGHT to the next 10: 160, 170, LEFT 160 (got %.0f %.0f %.0f)",
          up1, up2, spm);
    rep_run(&c, &t, 10000);
    CHECK(fabsf(music_tempo() - 160.0f) <= 1.0f, "music at the manual cadence: %.1f", music_tempo());

    press(BTN_PLAY, EV_LONG);
    CHECK(!control_manual() && replay_pos_s() < 0.1f, "hold PLAY again: back to the recording from the start");
    rep_run(&c, &t, 8000);
    CHECK(cadence_valid(&c) && fabsf(cadence_spm(&c) - 158.0f) <= 1.0f, "recording again: %.1f spm",
          cadence_spm(&c));

    hook_cad = NULL;
    replay_close();
    free(imu_bin);
    imu_bin = NULL;
    control_init();
    printf("replay controls: pause/resume in place, manual from 158 -> 160 -> 170 -> 160, back to the recording\n");
}

static void write_rec(const char *path)
{
    FILE *f = fopen(path, "wb");
    if (!f) return;
    uint8_t h[44] = { 0 };
    uint32_t data = (uint32_t)(rec_n * 4);
    memcpy(h, "RIFF", 4); put32(h + 4, 36 + data); memcpy(h + 8, "WAVEfmt ", 8);
    put32(h + 16, 16); h[20] = 1; h[22] = 2; put32(h + 24, SR); put32(h + 28, SR * 4); h[32] = 4; h[34] = 16;
    memcpy(h + 36, "data", 4); put32(h + 40, data);
    fwrite(h, 1, 44, f);
    fwrite(rec, 4, rec_n, f);
    fclose(f);
}

void test_music(int save)
{
    boot();
    test_fixed_cadence();
    test_convergence();
    test_sweep();
    test_target_mode();
    test_volume();
    test_buttons();
    test_track_end();
    test_imu_cadence_route();
    test_underruns();
    if (save) write_rec("sim_output.wav");
    test_no_card();
    test_follow_only();
    test_replay();
    test_replay_controls();
    char line[256];
    control_status_line(line, sizeof(line));
    printf("  stat: %s\n", line);
    free(rec);
}
