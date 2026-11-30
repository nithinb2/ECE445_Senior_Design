#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test.h"
#include "track_index.h"
#include "track_select.h"
#include "wav.h"
#include "wsola.h"

#define SR 44100

int failures;

static uint32_t rng = 1;
static float noise(void)
{
    rng = rng * 1664525u + 1013904223u;
    return (float)(int32_t)rng / 2147483648.0f;
}

/* Drum loop: noise burst on every beat over a quiet 220 Hz tone. */
static int16_t *drum_loop(float bpm, float seconds, size_t *frames)
{
    size_t n = (size_t)(seconds * SR);
    int16_t *x = malloc(n * 2 * sizeof(int16_t));
    float period = 60.0f * SR / bpm;
    for (size_t i = 0; i < n; i++) {
        float t = fmodf((float)i, period) / SR;
        float v = 2000.0f * sinf(6.2831853f * 220.0f * i / SR) + 14000.0f * expf(-t * 60.0f) * noise();
        x[2 * i] = (int16_t)v;
        x[2 * i + 1] = (int16_t)(0.8f * v);
    }
    *frames = n;
    return x;
}

static int16_t *stretch(const int16_t *x, size_t n, float ratio, size_t *out_frames)
{
    static wsola_t w;
    size_t cap = (size_t)(n / ratio) + 2 * WSOLA_FRAME;
    int16_t *out = malloc(cap * 2 * sizeof(int16_t));
    size_t pos = 0, o = 0;

    wsola_init(&w);
    wsola_set_ratio(&w, ratio);
    for (;;) {
        while (!wsola_ready(&w) && pos < n) {
            size_t chunk = 100 + (rng >> 8) % 600;   /* uneven reads like the SD card */
            noise();
            if (chunk > n - pos) chunk = n - pos;
            pos += wsola_write(&w, &x[2 * pos], chunk);
        }
        if (!wsola_ready(&w) || o + WSOLA_HOP > cap) break;
        wsola_process(&w, &out[2 * o]);
        o += WSOLA_HOP;
    }
    *out_frames = o;
    return out;
}

static float measure_bpm(const int16_t *x, size_t n)
{
    const int win = 256;
    float prev = 0.0f, first = -1.0f, last = 0.0f;
    int beats = 0;
    size_t hold = 0;
    for (size_t i = 0; i + win < n; i += win) {
        float e = 0.0f;
        for (int k = 0; k < win; k++) e += fabsf((float)x[2 * (i + k)]);
        e /= win;
        if (i >= hold && e > 4000.0f && prev <= 4000.0f) {
            if (first < 0.0f) first = (float)i;
            last = (float)i;
            beats++;
            hold = i + SR / 5;
        }
        prev = e;
    }
    return beats > 1 ? 60.0f * SR * (beats - 1) / (last - first) : 0.0f;
}

static void write_wav(const char *path, const int16_t *x, size_t frames)
{
    FILE *f = fopen(path, "wb");
    if (!f) return;
    uint32_t data = (uint32_t)(frames * 4), riff = 36 + data, sr = SR, br = SR * 4, fmt = 16;
    uint16_t pcm = 1, ch = 2, align = 4, bits = 16;
    fwrite("RIFF", 1, 4, f); fwrite(&riff, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f);
    fwrite(&fmt, 4, 1, f); fwrite(&pcm, 2, 1, f); fwrite(&ch, 2, 1, f); fwrite(&sr, 4, 1, f);
    fwrite(&br, 4, 1, f); fwrite(&align, 2, 1, f); fwrite(&bits, 2, 1, f);
    fwrite("data", 1, 4, f); fwrite(&data, 4, 1, f); fwrite(x, 4, frames, f);
    fclose(f);
}

static void test_wsola(int save)
{
    size_t n;
    int16_t *x = drum_loop(120.0f, 12.0f, &n);
    if (save) write_wav("loop_120.wav", x, n);

    const float ratios[] = { 0.90f, 1.00f, 1.05f, 1.10f };
    for (int r = 0; r < 4; r++) {
        size_t m;
        int16_t *y = stretch(x, n, ratios[r], &m);
        float expect = n / ratios[r];
        CHECK(fabsf(m - expect) < 2 * WSOLA_FRAME, "ratio %.2f: %zu frames, expected ~%.0f", ratios[r], m, expect);

        float bpm = measure_bpm(y, m);
        CHECK(fabsf(bpm - 120.0f * ratios[r]) < 1.0f, "ratio %.2f: %.2f BPM, expected %.2f", ratios[r], bpm, 120.0f * ratios[r]);
        printf("wsola ratio %.2f -> %.2f BPM, %zu frames\n", ratios[r], bpm, m);

        if (ratios[r] == 1.00f) {
            int err = 0;
            for (size_t i = WSOLA_HOP; i + WSOLA_FRAME < m; i++)
                for (int c = 0; c < 2; c++) {
                    int d = abs(y[2 * i + c] - x[2 * i + c]);
                    if (d > err) err = d;
                }
            CHECK(err <= 3, "ratio 1.00 should pass audio through, max error %d", err);
        }
        if (save) {
            char name[32];
            snprintf(name, sizeof(name), "loop_120_x%.2f.wav", ratios[r]);
            write_wav(name, y, m);
        }
        free(y);
    }
    free(x);
}

static void test_index(void)
{
    const char csv[] =
        "file,bpm,confidence,first_beat_s,duration_s,title\r\n"
        "TRK001.WAV,85.5,3.1,0.12,201.4,slow\r\n"
        "TRK002.WAV,120,4.0,0.5,180,\"Song, with comma\"\r\n"
        "\r\n"
        "BROKEN.WAV,abc,1,1,1,x\n"
        "TRK003.WAV,172.25,2.2,0.031,240.0,last";
    track_index_t idx;
    int n = track_index_parse(&idx, csv, sizeof(csv) - 1);
    CHECK(n == 3, "parsed %d tracks, expected 3", n);
    CHECK(strcmp(idx.tracks[0].file, "TRK001.WAV") == 0, "file %s", idx.tracks[0].file);
    CHECK(fabsf(idx.tracks[0].bpm - 85.5f) < 1e-3f, "bpm %f", idx.tracks[0].bpm);
    CHECK(fabsf(idx.tracks[1].duration_s - 180.0f) < 1e-3f, "duration %f", idx.tracks[1].duration_s);
    CHECK(fabsf(idx.tracks[2].first_beat_s - 0.031f) < 1e-4f, "first beat %f", idx.tracks[2].first_beat_s);
    CHECK(strcmp(idx.tracks[0].title, "slow") == 0, "title '%s'", idx.tracks[0].title);
    CHECK(strcmp(idx.tracks[1].title, "Song, with comma") == 0, "quoted title '%s'", idx.tracks[1].title);
    CHECK(strcmp(idx.tracks[2].title, "last") == 0, "title '%s'", idx.tracks[2].title);

    const char quoted[] = "TRK009.WAV,100,1,0,60,\"Say \"\"Hi\"\" to a very long title that keeps going\"\n";
    track_index_parse(&idx, quoted, sizeof(quoted) - 1);
    CHECK(idx.count == 1 && strcmp(idx.tracks[0].title, "Say \"Hi\" to a very long") == 0, "escaped title '%s'", idx.tracks[0].title);
}

static void add(track_index_t *idx, const char *file, float bpm)
{
    track_t *t = &idx->tracks[idx->count++];
    memset(t, 0, sizeof(*t));
    strcpy(t->file, file);
    t->bpm = bpm;
}

static void test_select(void)
{
    track_index_t idx = { .count = 0 };
    add(&idx, "TRK001.WAV", 85.0f);
    add(&idx, "TRK002.WAV", 120.0f);
    add(&idx, "TRK003.WAV", 150.0f);
    add(&idx, "TRK004.WAV", 172.0f);
    add(&idx, "TRK005.WAV", 185.0f);

    struct { float spm; const char *file; float mult; } cases[] = {
        { 150, "TRK003.WAV", 1.0f }, { 173, "TRK004.WAV", 1.0f }, { 170, "TRK001.WAV", 2.0f }, { 190, "TRK005.WAV", 1.0f },
        { 175, "TRK004.WAV", 1.0f }, { 90, "TRK005.WAV", 0.5f }, { 240, "TRK002.WAV", 2.0f },
    };
    for (unsigned i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        track_match_t m;
        bool ok = track_select(&idx, cases[i].spm, NULL, &m);
        CHECK(ok && strcmp(m.track->file, cases[i].file) == 0 && m.multiplier == cases[i].mult,
              "%.0f spm -> %s x%.1f", cases[i].spm, ok ? m.track->file : "none", ok ? m.multiplier : 0.0f);
        CHECK(ok && fabsf(track_playback_bpm(&m) - cases[i].spm) < 1.0f, "%.0f spm plays at %.2f",
              cases[i].spm, ok ? track_playback_bpm(&m) : 0.0f);
    }

    track_match_t m;
    track_select(&idx, 150, NULL, &m);
    CHECK(track_update_ratio(&m, 160) && fabsf(m.ratio - 160.0f / 150.0f) < 1e-4f, "follow 160 spm");
    CHECK(!track_update_ratio(&m, 170), "170 spm is past the stretch limit for 150 BPM");

    const track_t *prev = m.track;
    CHECK(track_select(&idx, 160, prev, &m) && m.track != prev, "exclude current track");
    CHECK(!track_select(&idx, 50, NULL, &m), "no track for 50 spm");
}

static void put32(uint8_t *p, uint32_t v) { for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> (8 * i)); }
static void put16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }

static void test_wav(void)
{
    uint8_t h[128] = { 0 };
    memcpy(h, "RIFF", 4); put32(h + 4, 1000); memcpy(h + 8, "WAVE", 4);
    memcpy(h + 12, "fmt ", 4); put32(h + 16, 16);
    put16(h + 20, 1); put16(h + 22, 2); put32(h + 24, 44100); put32(h + 28, 176400); put16(h + 32, 4); put16(h + 34, 16);
    memcpy(h + 36, "LIST", 4); put32(h + 40, 5);                   /* odd size, padded */
    memcpy(h + 50, "data", 4); put32(h + 54, 4000);

    wav_info_t info;
    CHECK(wav_parse_header(h, sizeof(h), &info), "parse header");
    CHECK(info.data_offset == 58 && info.data_bytes == 4000, "data at %u, %u bytes", info.data_offset, info.data_bytes);
    CHECK(wav_is_playable(&info), "playable");

    put32(h + 24, 48000);
    CHECK(wav_parse_header(h, sizeof(h), &info) && !wav_is_playable(&info), "48 kHz not playable");
    put16(h + 20, 3);
    CHECK(!wav_parse_header(h, sizeof(h), &info), "float WAV rejected");
}

int main(int argc, char **argv)
{
    int save = argc > 1 && strcmp(argv[1], "--wav") == 0;
    test_index();
    test_select();
    test_wav();
    test_wsola(save);
    printf("-- IMU, buttons, effects, battery, screen\n");
    test_imu();
    test_input();
    test_fx();
    test_ui(save);
    printf("-- cadence detection\n");
    test_cadence();
    test_imu_sim();
    printf("-- playback simulation\n");
    test_music(save);
    printf(failures ? "%d FAILED\n" : "all passed\n", failures);
    return failures != 0;
}
