/* Time-critical: keep it optimized even in a -O0 Debug build. */
#pragma GCC optimize("O2")

#include "cadence.h"

#include <math.h>
#include <string.h>

#define GRAVITY_TAU_S   1.0f
#define SETTLE_S        1.5f       /* extra wait after a reset: the gravity estimate starts from one sample */
#define BP_LOW_HZ       0.7f
#define BP_HIGH_HZ      5.0f
#define STILL_RMS_G     0.04f
#define PEAK_MIN        0.30f      /* normalized autocorrelation needed to accept a rhythm */
#define SCAN_FAST_SPM   215.0f     /* scan a little past the ranges so edge peaks are real peaks */
#define SCAN_SLOW_SPM   75.0f
#define MAX_SCAN        160

static float r_scan[MAX_SCAN];

static void biquad_design(float *c, float f, float fs, bool high)
{
    float w = 6.2831853f * f / fs;
    float cs = cosf(w), al = sinf(w) / (2.0f * 0.70710678f);
    float a0 = 1.0f + al;
    c[0] = (high ? (1.0f + cs) : (1.0f - cs)) * 0.5f / a0;
    c[1] = (high ? -(1.0f + cs) : (1.0f - cs)) / a0;
    c[2] = -2.0f * cs / a0;
    c[3] = (1.0f - al) / a0;
}

static inline float biquad(const float *c, float *z, float x)
{
    float y = c[0] * x + z[0];
    z[0] = c[1] * x - c[2] * y + z[1];
    z[1] = c[0] * x - c[3] * y;
    return y;
}

void cadence_set_fs(cadence_t *c, float fs)
{
    c->fs = fs;
    c->alpha = 1.0f / (fs * GRAVITY_TAU_S);
    biquad_design(c->hp, BP_LOW_HZ, fs, true);
    biquad_design(c->lp, BP_HIGH_HZ, fs, false);
}

void cadence_reset(cadence_t *c)
{
    c->grav_init = false;
    memset(c->hp_z, 0, sizeof(c->hp_z));
    memset(c->lp_z, 0, sizeof(c->lp_z));
    memset(c->buf, 0, sizeof(c->buf));
    c->head = 0;
    c->clean = 0;
    c->settling = true;
    c->n_est = 0;
    c->spm = 0.0f;
    c->quality = 0.0f;
    c->status = CAD_FILLING;
}

void cadence_init(cadence_t *c, float fs)
{
    memset(c, 0, sizeof(*c));
    cadence_set_fs(c, fs);
    cadence_reset(c);
}

void cadence_push(cadence_t *c, float ax, float ay, float az)
{
    float *g = c->grav;
    if (!c->grav_init) {
        g[0] = ax; g[1] = ay; g[2] = az;
        c->grav_init = true;
    } else {
        g[0] += (ax - g[0]) * c->alpha;
        g[1] += (ay - g[1]) * c->alpha;
        g[2] += (az - g[2]) * c->alpha;
    }
    float gm = sqrtf(g[0] * g[0] + g[1] * g[1] + g[2] * g[2]);
    float v = gm > 0.1f ? (ax * g[0] + ay * g[1] + az * g[2]) / gm : 0.0f;

    v = biquad(c->hp, c->hp_z, v);
    v = biquad(c->lp, c->lp_z, v);

    c->buf[c->head] = v;
    c->head = (uint16_t)((c->head + 1) % CAD_WIN);
    if (c->clean < 0xFFFFFFFFu) c->clean++;
}

void cadence_fault(cadence_t *c, cad_fault_t f)
{
    if ((unsigned)f < sizeof(c->faults) / sizeof(c->faults[0])) c->faults[f]++;
    c->clean = 0;
    c->n_est = 0;
    c->status = CAD_FILLING;
}

/* Normalized autocorrelation at one lag, using every step-th sample. */
static float r_at(const float *x, int n, int lag, int step)
{
    float xy = 0.0f, e1 = 0.0f, e2 = 0.0f;
    for (int i = 0; i + lag < n; i += step) {
        float a = x[i], b = x[i + lag];
        xy += a * b;
        e1 += a * a;
        e2 += b * b;
    }
    float d = sqrtf(e1 * e2);
    return d > 0.0f ? xy / d : 0.0f;
}

static float parabola(float ym, float y0, float yp)
{
    float d = ym - 2.0f * y0 + yp;
    if (d >= 0.0f) return 0.0f;
    float off = 0.5f * (ym - yp) / d;
    return off > 0.5f ? 0.5f : off < -0.5f ? -0.5f : off;
}

/* Best local maximum of the coarse scan (lags l0, l0+2, ...) with lag in [lo, hi]; returns its index. */
static int best_peak(int l0, int lo, int hi, int n_scan)
{
    int best = -1;
    for (int i = 1; i < n_scan - 1; i++) {
        int L = l0 + 2 * i;
        if (L < lo || L > hi) continue;
        if (r_scan[i] > r_scan[i - 1] && r_scan[i] >= r_scan[i + 1] && (best < 0 || r_scan[i] > r_scan[best]))
            best = i;
    }
    return best;
}

/* Full-resolution peak near lag c (searched over c-half..c+half), with parabolic interpolation. */
static float refine(const float *x, int n, int c, int half, float *r_peak)
{
    float rv[9];
    int m = 2 * half + 3;
    for (int j = 0; j < m; j++) rv[j] = r_at(x, n, c - half - 1 + j, 1);
    int bj = -1;
    for (int j = 1; j < m - 1; j++)
        if (rv[j] > rv[j - 1] && rv[j] >= rv[j + 1] && (bj < 0 || rv[j] > rv[bj])) bj = j;
    if (bj < 0) {
        *r_peak = 0.0f;
        return (float)c;
    }
    *r_peak = rv[bj];
    return (float)(c - half - 1 + bj) + parabola(rv[bj - 1], rv[bj], rv[bj + 1]);
}

float cadence_estimate(const float *x, int n, float fs, float *quality)
{
    int l0 = (int)floorf(60.0f * fs / SCAN_FAST_SPM);
    int l1 = (int)ceilf(60.0f * fs / SCAN_SLOW_SPM);
    if (l1 - l0 + 1 > MAX_SCAN) l1 = l0 + MAX_SCAN - 1;
    /* Coarse scan: every other lag, every other sample. */
    int n_scan = (l1 - l0) / 2 + 1;
    for (int i = 0; i < n_scan; i++) r_scan[i] = r_at(x, n, l0 + 2 * i, 2);

    /* Running range first so a runner's stride (two steps) is never taken for a slow walk. */
    int run_lo = (int)floorf(60.0f * fs / (SCAN_FAST_SPM - 5.0f));
    int run_hi = (int)ceilf(60.0f * fs / CAD_RUN_MIN);
    int walk_hi = (int)ceilf(60.0f * fs / CAD_WALK_MIN);

    int b = best_peak(l0, run_lo, run_hi, n_scan);
    if (b < 0 || r_scan[b] < PEAK_MIN) {
        b = best_peak(l0, run_hi, walk_hi, n_scan);
        if (b < 0 || r_scan[b] < PEAK_MIN) {
            if (quality) *quality = b < 0 ? 0.0f : r_scan[b];
            return 0.0f;
        }
    }

    float r1;
    float p1 = refine(x, n, l0 + 2 * b, 2, &r1);
    if (r1 < PEAK_MIN) {
        if (quality) *quality = r1;
        return 0.0f;
    }

    /* Refine with the peaks at two and three steps: same period, three times the lag resolution. */
    float num = p1, den = 1.0f;
    for (int k = 2; k <= 3; k++) {
        int c = (int)(k * p1 + 0.5f);
        if (c + 4 > (n * 3) / 5) break;
        float rk;
        float pk = refine(x, n, c, 2, &rk);
        if (rk < 0.5f * r1 || rk < 0.2f) continue;
        num += k * pk;
        den += (float)(k * k);
    }

    if (quality) *quality = r1;
    return 60.0f * fs * den / num;
}

/* Rotate the ring so buf[0] is the oldest sample. */
static void reverse(float *a, int i, int j)
{
    while (i < --j) {
        float t = a[i];
        a[i++] = a[j];
        a[j] = t;
    }
}

static void linearize(cadence_t *c)
{
    int h = c->head;
    if (h == 0) return;
    reverse(c->buf, 0, h);
    reverse(c->buf, h, CAD_WIN);
    reverse(c->buf, 0, CAD_WIN);
    c->head = 0;
}

static float median3(const float *e, int n)
{
    if (n == 1) return e[0];
    if (n == 2) return 0.5f * (e[0] + e[1]);
    float a = e[0], b = e[1], d = e[2];
    if (a > b) { float t = a; a = b; b = t; }
    if (b > d) b = d;
    return a > b ? a : b;
}

void cadence_update(cadence_t *c, uint32_t now_ms, uint32_t last_sample_ms)
{
    if (now_ms - last_sample_ms > CAD_TIMEOUT_MS) {
        if (c->status != CAD_NO_DATA) {
            cadence_fault(c, CAD_FAULT_TIMEOUT);
            c->status = CAD_NO_DATA;
        }
        return;
    }
    uint32_t need = CAD_WIN + (c->settling ? (uint32_t)(c->fs * SETTLE_S) : 0u);
    if (c->clean < need) {
        c->status = CAD_FILLING;
        c->n_est = 0;
        return;
    }
    c->settling = false;

    linearize(c);
    float e = 0.0f;
    for (int i = 0; i < CAD_WIN; i++) e += c->buf[i] * c->buf[i];
    if (sqrtf(e / CAD_WIN) < STILL_RMS_G) {
        c->status = CAD_STILL;
        c->n_est = 0;
        c->quality = 0.0f;
        return;
    }

    float spm = cadence_estimate(c->buf, CAD_WIN, c->fs, &c->quality);
    if (spm <= 0.0f) {
        c->status = CAD_NO_PEAK;
        c->n_est = 0;
        return;
    }

    if (c->n_est == 3) {
        c->est[0] = c->est[1];
        c->est[1] = c->est[2];
        c->n_est = 2;
    }
    c->est[c->n_est++] = spm;
    c->spm = median3(c->est, c->n_est);
    c->status = CAD_OK;
}

bool cadence_valid(const cadence_t *c)
{
    return c->status == CAD_OK;
}

float cadence_spm(const cadence_t *c)
{
    return c->status == CAD_OK ? c->spm : 0.0f;
}

const char *cadence_status_str(cad_status_t s)
{
    switch (s) {
    case CAD_OK:      return "ok";
    case CAD_FILLING: return "filling";
    case CAD_STILL:   return "still";
    case CAD_NO_PEAK: return "no rhythm";
    case CAD_NO_DATA: return "no data";
    }
    return "?";
}
