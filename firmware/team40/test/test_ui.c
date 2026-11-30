#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "audio_fx.h"
#include "buttons.h"
#include "gfx.h"
#include "imu_fifo.h"
#include "power.h"
#include "test.h"
#include "ui.h"

/* ---- IMU FIFO packets ---- */

static void pkt(uint8_t *p, uint8_t h, int16_t x, int16_t y, int16_t z)
{
    p[0] = h;
    p[1] = (uint8_t)(x >> 8); p[2] = (uint8_t)x;
    p[3] = (uint8_t)(y >> 8); p[4] = (uint8_t)y;
    p[5] = (uint8_t)(z >> 8); p[6] = (uint8_t)z;
    p[7] = 25;
}

void test_imu(void)
{
    uint8_t buf[8 * 6];
    pkt(buf + 0, 0x40, 100, -200, 2048);
    pkt(buf + 8, 0x42, -2048, 0, 1000);           /* ODR-change flag set: still a sample */
    pkt(buf + 16, 0x40, 32767, 0, 0);             /* full scale */
    pkt(buf + 24, 0x40, (int16_t)0x8000, 0, 0);   /* sensor's "no data" marker */
    pkt(buf + 32, 0x60, 1, 2, 3);                 /* gyro packet: not expected */
    pkt(buf + 40, 0x80, 0, 0, 0);                 /* FIFO empty */

    imu_sample_t s[8];
    imu_parse_t r;
    size_t n = imu_parse_fifo(buf, sizeof(buf), s, 8, &r);
    CHECK(n == 3 && r.samples == 3, "3 samples, got %zu", n);
    CHECK(s[0].x == 100 && s[0].y == -200 && s[0].z == 2048, "big-endian decode %d %d %d", s[0].x, s[0].y, s[0].z);
    CHECK(s[1].x == -2048 && !s[1].clip, "negative sample");
    CHECK(s[2].clip && r.clipped == 1, "full scale flagged as clipped");
    CHECK(r.invalid == 2, "invalid packets %u", r.invalid);
    CHECK(fabsf(s[0].z / IMU_LSB_PER_G - 1.0f) < 1e-6f, "2048 LSB = 1 g at +-16 g");

    n = imu_parse_fifo(buf, 12, s, 8, &r);
    CHECK(n == 1, "partial packet ignored");
}

/* ---- buttons ---- */

static int drain(buttons_t *b, btn_event_t *ev, int max)
{
    int n = 0;
    while (n < max && buttons_get(b, &ev[n])) n++;
    return n;
}

static void feed(buttons_t *b, uint8_t raw, int ms)
{
    for (int t = 0; t < ms; t += BTN_SAMPLE_MS) buttons_sample(b, raw);
}

void test_input(void)
{
    buttons_t b;
    btn_event_t ev[64];
    buttons_init(&b);

    /* Bounce shorter than 4 samples is ignored. */
    for (int i = 0; i < 10; i++) {
        buttons_sample(&b, 1 << BTN_UP);
        buttons_sample(&b, 0);
    }
    CHECK(drain(&b, ev, 64) == 0, "bounce rejected");

    feed(&b, 1 << BTN_UP, 15);
    CHECK(drain(&b, ev, 64) == 0, "3 samples is not yet a press");
    feed(&b, 1 << BTN_UP, 5);
    int n = drain(&b, ev, 64);
    CHECK(n == 1 && ev[0].btn == BTN_UP && ev[0].type == EV_PRESS, "press after 20 ms");
    feed(&b, 0, 40);
    CHECK(drain(&b, ev, 64) == 0, "release of an arrow makes no event");

    /* Held arrow repeats after 500 ms, every 150 ms. */
    feed(&b, 1 << BTN_RIGHT, 20 + 1000);
    n = drain(&b, ev, 64);
    int rep = 0;
    for (int i = 0; i < n; i++) rep += ev[i].type == EV_REPEAT;
    CHECK(ev[0].type == EV_PRESS && rep == 4, "1 s hold: press + %d repeats", rep);
    feed(&b, 0, 40);
    drain(&b, ev, 64);

    /* PLAY: short press fires on release, long press fires once at 2 s and no press after. */
    feed(&b, 1 << BTN_PLAY, 200);
    CHECK(drain(&b, ev, 64) == 0, "PLAY waits for release");
    feed(&b, 0, 40);
    n = drain(&b, ev, 64);
    CHECK(n == 1 && ev[0].btn == BTN_PLAY && ev[0].type == EV_PRESS, "short PLAY");
    feed(&b, 1 << BTN_PLAY, 2100);
    n = drain(&b, ev, 64);
    CHECK(n == 1 && ev[0].type == EV_LONG, "long PLAY at 2 s");
    feed(&b, 1 << BTN_PLAY, 2000);
    feed(&b, 0, 40);
    CHECK(drain(&b, ev, 64) == 0, "one long event, nothing on release");

    /* Two buttons at once both register. */
    feed(&b, (1 << BTN_UP) | (1 << BTN_LEFT), 25);
    CHECK(drain(&b, ev, 64) == 2, "simultaneous presses");
}

/* ---- audio effects ---- */

static float tone_gain(audio_fx_t *f, float hz)
{
    static int16_t buf[1024 * 2];
    double in = 0, out = 0;
    for (int blk = 0; blk < 40; blk++) {
        for (int i = 0; i < 1024; i++) {
            float v = 8000.0f * sinf(6.2831853f * hz * (blk * 1024 + i) / 44100.0f);
            buf[2 * i] = buf[2 * i + 1] = (int16_t)v;
            if (blk >= 20) in += (double)v * v;
        }
        fx_process(f, buf, 1024);
        if (blk >= 20)
            for (int i = 0; i < 1024; i++) out += (double)buf[2 * i] * buf[2 * i];
    }
    return (float)(10.0 * log10(out / in));
}

void test_fx(void)
{
    audio_fx_t f;
    fx_init(&f, 44100.0f);

    CHECK(fx_volume_gain(0) == 0.0f && fx_volume_gain(15) == 1.0f, "volume ends");
    for (int v = 1; v < 15; v++) {
        float db = 20.0f * log10f(fx_volume_gain(v));
        CHECK(fabsf(db + 3.0f * (15 - v)) < 0.01f, "level %d is %.2f dB", v, db);
    }
    fx_set_volume(&f, 20);
    CHECK(fx_volume(&f) == 15, "volume clamps high");
    fx_set_volume(&f, -3);
    CHECK(fx_volume(&f) == 0, "volume clamps low");
    fx_set_volume(&f, 15);

    CHECK(fx_cutoff_for_error(0.0f) == FX_LPF_OFF_HZ && fx_cutoff_for_error(-3.0f) == FX_LPF_OFF_HZ, "dead band");
    CHECK(fabsf(fx_cutoff_for_error(3.01f) / FX_LPF_START_HZ - 1.0f) < 0.02f, "just past the dead band");
    CHECK(fabsf(fx_cutoff_for_error(15.0f) - FX_LPF_MIN_HZ) < 1.0f && fabsf(fx_cutoff_for_error(-25.0f) - FX_LPF_MIN_HZ) < 1.0f,
          "strongest at 15 spm and beyond");
    float prev = FX_LPF_OFF_HZ;
    for (float e = 3.5f; e <= 15.0f; e += 0.5f) {
        float fc = fx_cutoff_for_error(e);
        CHECK(fc < prev, "cutoff falls as error grows (%.1f spm: %.0f Hz)", e, fc);
        prev = fc;
    }

    float pass = tone_gain(&f, 1000.0f);
    CHECK(fabsf(pass) < 0.05f, "filter off, full volume: unity (%.2f dB)", pass);

    fx_set_cutoff(&f, FX_LPF_MIN_HZ);
    for (int i = 0; i < 300; i++) {          /* let the slew finish (~4 s) */
        int16_t z[1024 * 2] = { 0 };
        fx_process(&f, z, 1024);
    }
    CHECK(fabsf(fx_cutoff(&f) - FX_LPF_MIN_HZ) < 1.0f && fx_muffle(&f) > 0.99f, "slewed to the strongest setting");
    float lo = tone_gain(&f, 100.0f), hi = tone_gain(&f, 4000.0f);
    CHECK(fabsf(lo) < 0.5f, "bass passes when muffled (%.2f dB)", lo);
    CHECK(hi < -30.0f, "4 kHz strongly cut when muffled (%.2f dB)", hi);

    /* Slew rate: 1.5 octaves per second, so going from off to strongest takes a few seconds. */
    fx_set_cutoff(&f, FX_LPF_OFF_HZ);
    int16_t z[1024 * 2] = { 0 };
    for (int i = 0; i < 43; i++) fx_process(&f, z, 1024);   /* 1 s */
    float oct = log2f(fx_cutoff(&f) / FX_LPF_MIN_HZ);
    CHECK(fabsf(oct - FX_SLEW_OCT_S) < 0.05f, "clears at %.2f octaves in 1 s", oct);

    /* Volume change ramps across the block instead of jumping. */
    fx_init(&f, 44100.0f);
    fx_set_volume(&f, 15);
    f.gain = 1.0f;
    for (int i = 0; i < 1024; i++) z[2 * i] = z[2 * i + 1] = 10000;
    fx_set_volume(&f, 0);
    fx_process(&f, z, 1024);
    int max_step = 0;
    for (int i = 1; i < 1024; i++) if (abs(z[2 * i] - z[2 * i - 2]) > max_step) max_step = abs(z[2 * i] - z[2 * i - 2]);
    CHECK(max_step < 20 && z[2 * 1023] == 0, "volume ramps (largest step %d)", max_step);

    /* Battery curve. */
    CHECK(battery_percent(4200) == 100 && battery_percent(3300) == 0 && battery_percent(3000) == 0, "battery ends");
    CHECK(battery_percent(3820) == 50, "3.82 V is about half");
    int last = -1;
    for (int mv = 3300; mv <= 4200; mv += 10) {
        int p = battery_percent(mv);
        CHECK(p >= last, "battery %% rises with voltage at %d mV", mv);
        last = p;
    }
    power_t pw;
    power_init(&pw, 3600);
    for (int i = 0; i < 60; i++) power_update(&pw, 3600 - i * 10);   /* drains below 3.30 V */
    CHECK(pw.shutdown && pw.mv < 3330.0f, "shuts down near 3.30 V (smoothed %.0f mV)", pw.mv);
    power_init(&pw, 3350);
    for (int i = 0; i < 8; i++) power_update(&pw, 3200);              /* 2 s dip under load */
    for (int i = 0; i < 8; i++) power_update(&pw, 3400);
    CHECK(!pw.shutdown, "a short dip doesn't shut down");
    power_init(&pw, 0);
    for (int i = 0; i < 40; i++) power_update(&pw, 0);
    CHECK(!pw.shutdown, "no battery reading (bench 3.3 V supply): stays on");
}

/* ---- screen ---- */

static void save_pbm(const gfx_t *g, const char *path)
{
    FILE *f = fopen(path, "wb");
    if (!f) return;
    fprintf(f, "P1\n%d %d\n", GFX_W, GFX_H);
    for (int y = 0; y < GFX_H; y++) {
        for (int x = 0; x < GFX_W; x++) fputc(gfx_get(g, x, y) ? '1' : '0', f);
        fputc('\n', f);
    }
    fclose(f);
}

static int lit(const gfx_t *g, int x0, int y0, int w, int h)
{
    int n = 0;
    for (int y = y0; y < y0 + h; y++)
        for (int x = x0; x < x0 + w; x++) n += gfx_get(g, x, y);
    return n;
}

void test_ui(int save)
{
    static gfx_t g;
    ui_state_t u = { 0 };
    u.cad_valid = true;
    u.cad = 172.4f;
    u.tempo = 172.4f;
    u.ratio = 1.02f;
    u.title = "Middle Ground";
    u.play = 1;
    u.volume = 10;
    u.battery = 78;
    u.pos_s = 30;
    u.dur_s = 120;
    ui_render(&g, &u);
    CHECK(lit(&g, 0, 13, 40, 16) > 40, "big cadence digits drawn");
    CHECK(lit(&g, 0, 51, 33, 1) == 33 && lit(&g, 34, 51, 90, 1) == 0, "progress bar at 25%%");
    if (save) save_pbm(&g, "ui_follow.pbm");

    u.target_mode = true;
    u.target = 170;
    u.cad = 181.0f;
    u.tempo = 170.0f;
    u.muffle = 0.6f;
    ui_render(&g, &u);
    if (save) save_pbm(&g, "ui_target.pbm");

    u.cad_valid = false;
    u.cad_status = "no data";
    u.error = "NO SD CARD";
    u.tempo = 0;
    u.play = 0;
    u.battery = -1;
    ui_render(&g, &u);
    CHECK(lit(&g, 0, 41, 128, 9) > 128 * 9 / 2, "error row is inverted");
    if (save) save_pbm(&g, "ui_error.pbm");

    u.error = NULL;
    u.banner = "TARGET MODE";
    u.cad_valid = true;
    u.cad_sim = true;
    ui_render(&g, &u);
    if (save) save_pbm(&g, "ui_banner.pbm");

    gfx_clear(&g);
    int x = gfx_text(&g, 0, 0, "Ag");
    CHECK(x == 12 && lit(&g, 0, 0, 12, 8) > 10, "small text");
    CHECK(gfx_text_big(&g, 0, 10, "8") == 11 && lit(&g, 0, 10, 10, 16) > 20, "big digit");
}
