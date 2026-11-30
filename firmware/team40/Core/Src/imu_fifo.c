#include "imu_fifo.h"

static inline int16_t be16(const uint8_t *p)
{
    return (int16_t)((uint16_t)p[0] << 8 | p[1]);
}

static inline int clipped(int16_t v)
{
    return v >= IMU_CLIP_RAW || v <= -IMU_CLIP_RAW;
}

size_t imu_parse_fifo(const uint8_t *buf, size_t n, imu_sample_t *out, size_t max_out, imu_parse_t *res)
{
    res->samples = res->clipped = res->invalid = 0;
    for (size_t i = 0; i + IMU_PKT_BYTES <= n && res->samples < max_out; i += IMU_PKT_BYTES) {
        const uint8_t *p = &buf[i];
        uint8_t h = p[0];
        if (h & IMU_HDR_EMPTY) break;
        if ((h & (IMU_HDR_ACCEL | IMU_HDR_GYRO | IMU_HDR_20BIT)) != IMU_HDR_ACCEL) {
            res->invalid++;
            continue;
        }
        imu_sample_t s = { be16(p + 1), be16(p + 3), be16(p + 5), 0 };
        if (s.x == INT16_MIN || s.y == INT16_MIN || s.z == INT16_MIN) {   /* sensor marks a missing sample */
            res->invalid++;
            continue;
        }
        s.clip = (uint8_t)(clipped(s.x) || clipped(s.y) || clipped(s.z));
        res->clipped += s.clip;
        out[res->samples++] = s;
    }
    return res->samples;
}
