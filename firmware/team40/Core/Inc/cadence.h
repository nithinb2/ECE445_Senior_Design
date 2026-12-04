#ifndef CADENCE_H
#define CADENCE_H

#include <stdbool.h>
#include <stdint.h>

#define CAD_FS_NOMINAL   200.0f
#define CAD_WIN          800        /* 4 s at 200 Hz */
#define CAD_RUN_MIN      140.0f
#define CAD_RUN_MAX      190.0f
#define CAD_WALK_MIN     80.0f
#define CAD_TIMEOUT_MS   300u       /* no samples for this long -> invalid */

typedef enum {
    CAD_OK = 0,
    CAD_FILLING,      /* fewer than 4 s of clean samples since the last fault */
    CAD_STILL,        /* not enough motion */
    CAD_NO_PEAK,      /* motion but no clear step rhythm */
    CAD_NO_DATA,      /* samples stopped arriving */
} cad_status_t;

typedef enum {
    CAD_FAULT_CLIP = 1,
    CAD_FAULT_GAP,
    CAD_FAULT_BAD_SAMPLE,
    CAD_FAULT_TIMEOUT,
} cad_fault_t;

typedef struct {
    float fs;
    float alpha;                /* gravity low-pass coefficient */
    float grav[3];
    bool  grav_init;
    float hp[4], lp[4];         /* biquad coefficients b0 b1 b2 a1 a2 packed as b0,b1,a1,a2 (b2 = b0) */
    float hp_z[2], lp_z[2];
    float buf[CAD_WIN];
    uint16_t head;
    uint32_t clean;             /* samples since last fault */
    bool  settling;             /* after a reset: gravity and filters still converging */
    uint32_t last_ms;
    bool  have_time;

    float est[3];               /* last raw estimates for the median */
    uint8_t n_est;
    float spm;
    float quality;              /* normalized autocorrelation at the chosen lag */
    cad_status_t status;
    uint32_t faults[5];
} cadence_t;

void cadence_init(cadence_t *c, float fs);
void cadence_set_fs(cadence_t *c, float fs);         /* measured IMU output rate */
void cadence_reset(cadence_t *c);

/* One accelerometer sample in g. */
void cadence_push(cadence_t *c, float ax, float ay, float az);
void cadence_fault(cadence_t *c, cad_fault_t f);     /* invalidates the current window */

/* Call every 250 ms. now_ms is the time of the call, last_sample_ms the time the newest sample arrived. */
void cadence_update(cadence_t *c, uint32_t now_ms, uint32_t last_sample_ms);

bool  cadence_valid(const cadence_t *c);
float cadence_spm(const cadence_t *c);
const char *cadence_status_str(cad_status_t s);

/* Exposed for tests: estimate cadence from a filtered window, returns 0 when no rhythm is found. */
float cadence_estimate(const float *x, int n, float fs, float *quality);

#endif
