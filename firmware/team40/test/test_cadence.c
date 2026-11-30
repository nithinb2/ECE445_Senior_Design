#include <math.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "cadence.h"
#include "test.h"

/* Synthetic hip-worn IMU: per-step impact pulses, left/right asymmetry, timing jitter,
   sway, a tilted and wobbling sensor, noise, and 16-bit quantization at +-16 g. */

typedef struct {
    float fs;
    float t;
    float next_step;
    float grid;
    bool drift;          /* independent step intervals instead of steps jittered around a metronome grid */
    float steps[4096];
    int n_steps;
    int k;
    bool walking;
    float asym;          /* amplitude of the weaker leg */
    uint32_t rng;
} sim_t;

static float uniform(sim_t *s)
{
    s->rng = s->rng * 1664525u + 1013904223u;
    return (float)(s->rng >> 8) / 16777216.0f;
}

static float gauss(sim_t *s)
{
    float u = uniform(s) + 1e-7f, v = uniform(s);
    return sqrtf(-2.0f * logf(u)) * cosf(6.2831853f * v);
}

static void sim_init(sim_t *s, float fs, bool walking, uint32_t seed)
{
    memset(s, 0, sizeof(*s));
    s->fs = fs;
    s->walking = walking;
    s->asym = 0.85f;
    s->rng = seed;
    s->next_step = 0.3f;
    s->grid = 0.3f;
}

static float pulse(float t, float c, float w)
{
    float d = (t - c) / w;
    return d * d > 30.0f ? 0.0f : expf(-d * d);
}

/* Advances one sample at the given cadence and returns acceleration in g. */
static void sim_step(sim_t *s, float spm, float *a)
{
    float t = s->t;
    while (t >= s->next_step - 0.5f) {
        if (s->n_steps < 4096) s->steps[s->n_steps++] = s->next_step;
        float T = 60.0f / spm;
        if (s->drift) {
            T *= 1.0f + 0.012f * gauss(s);
            T *= (s->n_steps & 1) ? 1.015f : 0.985f;   /* one leg's step is a little longer */
            s->next_step += T;
        } else {
            s->grid += T;
            s->next_step = s->grid + T * (0.012f * gauss(s) + ((s->n_steps & 1) ? 0.015f : 0.0f));
        }
    }

    float vert = 1.0f, lat = 0.0f, fwd = 0.0f;
    float T = 60.0f / spm;
    for (int i = s->n_steps - 1; i >= 0 && i >= s->n_steps - 4; i--) {
        float tk = s->steps[i];
        float amp = (i & 1) ? s->asym : 1.0f;
        if (s->walking)
            vert += amp * (0.35f * pulse(t, tk, 0.05f) + 0.25f * pulse(t, tk + 0.12f, 0.08f) + 0.2f * pulse(t, tk + 0.5f * T, 0.06f));
        else
            vert += amp * (1.6f * pulse(t, tk, 0.03f) + 1.0f * pulse(t, tk + 0.08f, 0.07f));
        fwd += amp * (s->walking ? 0.15f : 0.4f) * pulse(t, tk + 0.04f, 0.05f);
    }
    vert -= s->walking ? 0.08f : 0.45f;
    lat += 0.25f * sinf(3.14159265f * t / T);

    float pitch = 0.6f + 0.08f * sinf(6.2831853f * 0.3f * t), roll = 0.25f;
    float cp = cosf(pitch), sp = sinf(pitch), cr = cosf(roll), sr = sinf(roll);
    float x = fwd * cp + vert * sp;
    float z = -fwd * sp + vert * cp;
    float y = lat * cr - z * sr;
    z = lat * sr + z * cr;

    float v[3] = { x, y, z };
    for (int i = 0; i < 3; i++) {
        float raw = lrintf((v[i] + 0.03f * gauss(s)) * 2048.0f);
        if (raw > 32767.0f) raw = 32767.0f;
        if (raw < -32768.0f) raw = -32768.0f;
        a[i] = raw / 2048.0f;
    }
    s->t += 1.0f / s->fs;
}

/* True cadence over the 4 s before t: mean step interval of the steps inside it. */
static float true_spm(const sim_t *s, float t)
{
    int first = -1, last = -1;
    for (int i = 0; i < s->n_steps; i++) {
        if (s->steps[i] > t) break;
        if (s->steps[i] >= t - 4.0f) {
            if (first < 0) first = i;
            last = i;
        }
    }
    if (first < 0 || last <= first) return 0.0f;
    return 60.0f * (float)(last - first) / (s->steps[last] - s->steps[first]);
}

typedef float (*profile_fn)(float t);
static float prof_a, prof_b, prof_t;
static float prof_const(float t) { (void)t; return prof_a; }
static float prof_step(float t) { return t < prof_t ? prof_a : prof_b; }

typedef struct {
    float max_err;          /* over t >= settle_from */
    float settle;           /* time after prof_t until the estimate stays within 1 spm of the new cadence */
    int invalid;            /* updates without a valid estimate after warm-up */
    int updates;
} run_t;

static bool drift;

static run_t run(profile_fn prof, float seconds, bool walking, float asym, float sim_fs, float est_fs,
                 uint32_t seed, float settle_from)
{
    static sim_t s;
    static cadence_t c;
    sim_init(&s, sim_fs, walking, seed);
    s.asym = asym;
    s.drift = drift;
    cadence_init(&c, est_fs);

    run_t r = { 0, -1.0f, 0, 0 };
    float last_bad = -1.0f;
    float next_update = 0.25f;
    int n = (int)(seconds * sim_fs);
    for (int i = 0; i < n; i++) {
        float a[3];
        sim_step(&s, prof(s.t), a);
        cadence_push(&c, a[0], a[1], a[2]);
        if (s.t >= next_update) {
            next_update += 0.25f;
            uint32_t ms = (uint32_t)(s.t * 1000.0f);
            cadence_update(&c, ms, ms);
            if (s.t < settle_from) continue;
            r.updates++;
            float truth = drift ? true_spm(&s, s.t) : prof(s.t);
            if (!cadence_valid(&c)) {
                r.invalid++;
                last_bad = s.t;
                continue;
            }
            float err = fabsf(cadence_spm(&c) - truth);
            if (err > r.max_err && (s.t < prof_t || s.t > prof_t + 6.0f)) r.max_err = err;
            if (err > 1.0f && s.t > prof_t) last_bad = s.t;
        }
    }
    r.settle = last_bad < prof_t ? 0.0f : last_bad - prof_t;
    return r;
}

static void test_running(void)
{
    float worst = 0.0f;
    for (float spm = 140.0f; spm <= 190.0f; spm += 5.0f) {
        for (uint32_t seed = 1; seed <= 3; seed++) {
            prof_a = spm;
            prof_t = 1e9f;
            run_t r = run(prof_const, 30.0f, false, 0.85f, 200.0f, 200.0f, seed * 7919u, 5.0f);
            CHECK(r.invalid == 0, "%.0f spm seed %u: %d of %d updates invalid", spm, seed, r.invalid, r.updates);
            CHECK(r.max_err <= 1.0f, "%.0f spm seed %u: max error %.2f spm", spm, seed, r.max_err);
            if (r.max_err > worst) worst = r.max_err;
        }
    }
    printf("cadence 140-190 spm running: worst error %.2f spm\n", worst);
}

static void test_drifting_gait(void)
{
    /* Free running without a metronome: compare with the cadence actually stepped in the window. */
    drift = true;
    float worst = 0.0f;
    for (float spm = 145.0f; spm <= 190.0f; spm += 15.0f) {
        prof_a = spm;
        prof_t = 1e9f;
        run_t r = run(prof_const, 30.0f, false, 0.85f, 200.0f, 200.0f, 77, 5.0f);
        CHECK(r.invalid == 0 && r.max_err <= 1.5f, "%.0f spm free gait: err %.2f, %d invalid", spm, r.max_err, r.invalid);
        if (r.max_err > worst) worst = r.max_err;
    }
    drift = false;
    printf("cadence free gait (no metronome): worst error %.2f spm\n", worst);
}

static void test_asymmetric(void)
{
    /* A strongly uneven gait at 180 must not be read as a 90 spm walk. */
    prof_a = 180.0f;
    prof_t = 1e9f;
    run_t r = run(prof_const, 30.0f, false, 0.55f, 200.0f, 200.0f, 99, 5.0f);
    CHECK(r.invalid == 0 && r.max_err <= 1.0f, "180 spm uneven gait: err %.2f, %d invalid", r.max_err, r.invalid);
}

static void test_walking(void)
{
    float worst = 0.0f;
    for (float spm = 90.0f; spm <= 130.0f; spm += 10.0f) {
        prof_a = spm;
        prof_t = 1e9f;
        run_t r = run(prof_const, 30.0f, true, 0.9f, 200.0f, 200.0f, 1234, 5.0f);
        CHECK(r.invalid == 0 && r.max_err <= 2.0f, "%.0f spm walking: err %.2f, %d invalid", spm, r.max_err, r.invalid);
        if (r.max_err > worst) worst = r.max_err;
    }
    printf("cadence 90-130 spm walking: worst error %.2f spm\n", worst);
}

static void test_step_change(void)
{
    const float pairs[][2] = { { 160, 175 }, { 175, 160 }, { 140, 160 }, { 190, 170 } };
    for (unsigned i = 0; i < 4; i++) {
        prof_a = pairs[i][0];
        prof_b = pairs[i][1];
        prof_t = 20.0f;
        run_t r = run(prof_step, 40.0f, false, 0.85f, 200.0f, 200.0f, 42 + i, 5.0f);
        CHECK(r.settle >= 0.0f && r.settle <= 6.0f, "%.0f -> %.0f spm settles in %.2f s", prof_a, prof_b, r.settle);
        printf("cadence %.0f -> %.0f spm: settled in %.2f s\n", prof_a, prof_b, r.settle);
    }
}

static void test_rate_correction(void)
{
    /* IMU running 1.5% fast: wrong if uncorrected, right once the measured rate is used. */
    prof_a = 170.0f;
    prof_t = 1e9f;
    run_t bad = run(prof_const, 20.0f, false, 0.85f, 203.0f, 200.0f, 5, 5.0f);
    run_t good = run(prof_const, 20.0f, false, 0.85f, 203.0f, 203.0f, 5, 5.0f);
    CHECK(bad.max_err > 1.5f, "uncorrected rate error should show, got %.2f", bad.max_err);
    CHECK(good.max_err <= 1.0f, "corrected rate: err %.2f", good.max_err);
}

static void test_faults(void)
{
    static sim_t s;
    static cadence_t c;
    sim_init(&s, 200.0f, false, 3);
    cadence_init(&c, 200.0f);
    float a[3];
    uint32_t ms = 0;

    for (int i = 0; i < 200 * 10; i++) {
        sim_step(&s, 170.0f, a);
        cadence_push(&c, a[0], a[1], a[2]);
        if (i % 50 == 49) { ms = (uint32_t)(s.t * 1000); cadence_update(&c, ms, ms); }
    }
    CHECK(cadence_valid(&c), "valid after 10 s of running");

    /* Sensor stops: invalid within 1 s. */
    uint32_t stop = ms, t_invalid = 0;
    for (uint32_t now = stop + 250; now <= stop + 2000; now += 250) {
        cadence_update(&c, now, stop);
        if (!cadence_valid(&c) && !t_invalid) t_invalid = now - stop;
    }
    CHECK(t_invalid > 0 && t_invalid <= 1000, "stopped acquisition invalid after %u ms", t_invalid);
    CHECK(c.status == CAD_NO_DATA, "status %s", cadence_status_str(c.status));

    /* Data resumes: needs a full clean window before it is valid again. */
    float resumed = s.t, valid_at = -1.0f;
    for (int i = 0; i < 200 * 8; i++) {
        sim_step(&s, 170.0f, a);
        cadence_push(&c, a[0], a[1], a[2]);
        if (i % 50 == 49) {
            ms = (uint32_t)(s.t * 1000);
            cadence_update(&c, ms, ms);
            if (cadence_valid(&c) && valid_at < 0) valid_at = s.t - resumed;
        }
    }
    CHECK(valid_at >= 4.0f && valid_at <= 4.6f, "valid again %.2f s after data resumed", valid_at);

    /* A clipped sample invalidates every window that contains it. */
    cadence_fault(&c, CAD_FAULT_CLIP);
    CHECK(!cadence_valid(&c), "clip invalidates immediately");
    float clip_t = s.t, back = -1.0f;
    for (int i = 0; i < 200 * 6; i++) {
        sim_step(&s, 170.0f, a);
        cadence_push(&c, a[0], a[1], a[2]);
        if (i % 50 == 49) {
            ms = (uint32_t)(s.t * 1000);
            cadence_update(&c, ms, ms);
            if (cadence_valid(&c) && back < 0) back = s.t - clip_t;
        }
    }
    CHECK(back >= 3.99f, "window with a clipped sample reported valid after %.2f s", back);
    CHECK(c.faults[CAD_FAULT_CLIP] == 1 && c.faults[CAD_FAULT_TIMEOUT] == 1, "fault counters");

    /* Standing still is not a cadence. */
    cadence_init(&c, 200.0f);
    for (int i = 0; i < 200 * 6; i++) {
        cadence_push(&c, 0.5f + 0.01f * gauss(&s), 0.1f + 0.01f * gauss(&s), 0.85f + 0.01f * gauss(&s));
        if (i % 50 == 49) cadence_update(&c, i * 5, i * 5);
    }
    CHECK(!cadence_valid(&c) && c.status == CAD_STILL, "still: status %s", cadence_status_str(c.status));
}

/* Used by the IMU simulation: one sample of a runner at the given cadence. */
void runner_sample(float fs, float spm, float *a)
{
    static sim_t s;
    static bool init;
    if (!init || s.fs != fs) {
        sim_init(&s, fs, false, 4242);
        init = true;
    }
    sim_step(&s, spm, a);
}

void test_cadence(void)
{
    test_running();
    test_asymmetric();
    test_drifting_gait();
    test_walking();
    test_step_change();
    test_rate_correction();
    test_faults();
}
