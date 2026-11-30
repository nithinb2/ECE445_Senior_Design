#ifndef AUDIO_FX_H
#define AUDIO_FX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define FX_VOL_LEVELS      16          /* 0 = mute ... 15 = full scale */
#define FX_VOL_STEP_DB     3.0f
#define FX_LPF_OFF_HZ      20000.0f
#define FX_LPF_MIN_HZ      350.0f      /* strongest muffling */
#define FX_LPF_START_HZ    6000.0f     /* first step past the dead band */
#define FX_DEADBAND_SPM    3.0f
#define FX_FULL_SPM        15.0f
#define FX_SLEW_OCT_S      1.5f        /* how fast the muffling comes on and clears */

typedef struct {
    float fs;
    int   vol;
    float gain, gain_target;
    float fc, fc_target;               /* Hz */
    float c[5];                        /* b0 b1 b2 a1 a2 */
    float z[2][2];
} audio_fx_t;

void  fx_init(audio_fx_t *f, float fs);
void  fx_set_volume(audio_fx_t *f, int level);
int   fx_volume(const audio_fx_t *f);
float fx_volume_gain(int level);

/* Target-mode feedback: off within the dead band, fully muffled at FX_FULL_SPM off target. */
float fx_cutoff_for_error(float spm_error);
void  fx_set_cutoff(audio_fx_t *f, float hz);   /* FX_LPF_OFF_HZ turns the filter off */
void  fx_reset(audio_fx_t *f);
float fx_cutoff(const audio_fx_t *f);
float fx_muffle(const audio_fx_t *f);           /* 0 = clear, 1 = fully muffled, for the display */

/* In place, interleaved stereo. */
void  fx_process(audio_fx_t *f, int16_t *buf, size_t frames);

#endif
