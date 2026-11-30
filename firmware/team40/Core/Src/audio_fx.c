/* Time-critical: keep it optimized even in a -O0 Debug build. */
#pragma GCC optimize("O2")

#include "audio_fx.h"

#include <math.h>
#include <string.h>

static float clampf(float x, float lo, float hi)
{
    return x < lo ? lo : x > hi ? hi : x;
}

float fx_volume_gain(int level)
{
    if (level <= 0) return 0.0f;
    if (level >= FX_VOL_LEVELS - 1) return 1.0f;
    return powf(10.0f, -(float)(FX_VOL_LEVELS - 1 - level) * FX_VOL_STEP_DB / 20.0f);
}

void fx_reset(audio_fx_t *f)
{
    memset(f->z, 0, sizeof(f->z));
}

void fx_init(audio_fx_t *f, float fs)
{
    memset(f, 0, sizeof(*f));
    f->fs = fs;
    f->fc = f->fc_target = FX_LPF_OFF_HZ;
    fx_set_volume(f, 10);
    f->gain = f->gain_target;
}

void fx_set_volume(audio_fx_t *f, int level)
{
    if (level < 0) level = 0;
    if (level > FX_VOL_LEVELS - 1) level = FX_VOL_LEVELS - 1;
    f->vol = level;
    f->gain_target = fx_volume_gain(level);
}

int fx_volume(const audio_fx_t *f)
{
    return f->vol;
}

float fx_cutoff_for_error(float err)
{
    err = fabsf(err);
    if (err <= FX_DEADBAND_SPM) return FX_LPF_OFF_HZ;
    float k = clampf((err - FX_DEADBAND_SPM) / (FX_FULL_SPM - FX_DEADBAND_SPM), 0.0f, 1.0f);
    return FX_LPF_START_HZ * powf(FX_LPF_MIN_HZ / FX_LPF_START_HZ, k);   /* log sweep */
}

void fx_set_cutoff(audio_fx_t *f, float hz)
{
    f->fc_target = clampf(hz, FX_LPF_MIN_HZ, FX_LPF_OFF_HZ);
}

float fx_cutoff(const audio_fx_t *f)
{
    return f->fc;
}

float fx_muffle(const audio_fx_t *f)
{
    if (f->fc >= FX_LPF_OFF_HZ) return 0.0f;
    return clampf(log2f(FX_LPF_OFF_HZ / f->fc) / log2f(FX_LPF_OFF_HZ / FX_LPF_MIN_HZ), 0.0f, 1.0f);
}

static void design(audio_fx_t *f)
{
    float w = 6.2831853f * f->fc / f->fs;
    float cs = cosf(w), al = sinf(w) / (2.0f * 0.70710678f), a0 = 1.0f + al;
    f->c[0] = 0.5f * (1.0f - cs) / a0;
    f->c[1] = (1.0f - cs) / a0;
    f->c[2] = f->c[0];
    f->c[3] = -2.0f * cs / a0;
    f->c[4] = (1.0f - al) / a0;
}

/* Moves the cutoff toward its target on a log scale, at most FX_SLEW_OCT_S octaves per second. */
static void slew(audio_fx_t *f, size_t frames)
{
    if (f->fc == f->fc_target) return;
    float max_oct = FX_SLEW_OCT_S * (float)frames / f->fs;
    float d = log2f(f->fc_target / f->fc);
    d = clampf(d, -max_oct, max_oct);
    f->fc *= exp2f(d);
    if (fabsf(log2f(f->fc_target / f->fc)) < 1e-3f) f->fc = f->fc_target;
}

void fx_process(audio_fx_t *f, int16_t *buf, size_t frames)
{
    float was = f->fc;
    slew(f, frames);
    bool lpf = f->fc < FX_LPF_OFF_HZ;
    if (lpf && (f->fc != was || was >= FX_LPF_OFF_HZ)) design(f);
    if (!lpf && was < FX_LPF_OFF_HZ) fx_reset(f);

    /* Ramp the gain across the block so volume steps don't click. */
    float g = f->gain, dg = (f->gain_target - f->gain) / (float)frames;
    if (!lpf && dg == 0.0f && g == 1.0f) return;
    const float *c = f->c;
    for (size_t i = 0; i < frames; i++) {
        g += dg;
        for (int ch = 0; ch < 2; ch++) {
            float x = buf[2 * i + ch];
            if (lpf) {
                float *z = f->z[ch];
                float y = c[0] * x + z[0];
                z[0] = c[1] * x - c[3] * y + z[1];
                z[1] = c[2] * x - c[4] * y;
                x = y;
            }
            x = x * g + (x >= 0.0f ? 0.5f : -0.5f);
            buf[2 * i + ch] = (int16_t)(x > 32767.0f ? 32767 : x < -32768.0f ? -32768 : (int)x);
        }
    }
    f->gain = f->gain_target;
}
