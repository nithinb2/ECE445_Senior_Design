#ifndef IMU_H
#define IMU_H

#include <stdbool.h>
#include <stdint.h>
#include "cadence.h"

typedef struct {
    bool     ok;              /* WHO_AM_I and configuration read back correctly */
    uint32_t samples;
    uint32_t last_ms;         /* when the newest sample was read */
    float    rate_hz;         /* measured output data rate */
    uint32_t overflows;
    uint32_t clipped;
    uint32_t invalid;
    uint32_t comm_errors;
    uint32_t reinits;
    int16_t  raw[3];          /* newest sample */
} imu_stats_t;

bool imu_init(void);                          /* ICM-42688-P: +-16 g, 200 Hz, FIFO stream */
void imu_poll(cadence_t *c, uint32_t now_ms);  /* call every ~20 ms; FIFO holds ~1.2 s */
void imu_sleep(void);
const imu_stats_t *imu_stats(void);

#endif
