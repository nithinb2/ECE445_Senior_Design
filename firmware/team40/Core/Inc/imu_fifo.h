#ifndef IMU_FIFO_H
#define IMU_FIFO_H

#include <stddef.h>
#include <stdint.h>

/* ICM-42688-P FIFO with only the accelerometer enabled: 8-byte packets
   (header, accel X/Y/Z big-endian, temperature). */
#define IMU_PKT_BYTES    8
#define IMU_LSB_PER_G    2048.0f      /* +-16 g */
#define IMU_CLIP_RAW     32700

#define IMU_HDR_EMPTY    0x80
#define IMU_HDR_ACCEL    0x40
#define IMU_HDR_GYRO     0x20
#define IMU_HDR_20BIT    0x10

typedef struct {
    int16_t x, y, z;
    uint8_t clip;         /* an axis is at full scale */
} imu_sample_t;

typedef struct {
    uint16_t samples;
    uint16_t clipped;     /* samples at full scale */
    uint16_t invalid;     /* packets that should have held a sample but didn't */
} imu_parse_t;

/* Parses whole packets from buf, writes up to max_out samples. */
size_t imu_parse_fifo(const uint8_t *buf, size_t n, imu_sample_t *out, size_t max_out, imu_parse_t *res);

#endif
