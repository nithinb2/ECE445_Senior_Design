#include "imu.h"

#include <string.h>

#include "imu_fifo.h"
#include "main.h"

extern SPI_HandleTypeDef hspi1;

#define REG_DEVICE_CONFIG     0x11
#define REG_FIFO_CONFIG       0x16
#define REG_INT_STATUS        0x2D
#define REG_FIFO_COUNTH       0x2E
#define REG_FIFO_DATA         0x30
#define REG_SIGNAL_PATH_RESET 0x4B
#define REG_PWR_MGMT0         0x4E
#define REG_ACCEL_CONFIG0     0x50
#define REG_FIFO_CONFIG1      0x5F
#define REG_WHO_AM_I          0x75

#define WHO_AM_I_VAL          0x47
#define ACCEL_CONFIG0_VAL     0x07    /* +-16 g, 200 Hz */
#define FIFO_CONFIG_VAL       0x40    /* stream */
#define FIFO_CONFIG1_VAL      0x01    /* accel only */
#define PWR_MGMT0_VAL         0x03    /* accel low-noise, gyro off */
#define INT_FIFO_FULL         0x02

#define FIFO_MAX_BYTES        2048
#define READ_PKTS             64
#define RATE_MIN_SAMPLES      2000    /* 10 s before trusting the measured rate */

static uint8_t fifo[READ_PKTS * IMU_PKT_BYTES];
static imu_sample_t samples[READ_PKTS];
static imu_stats_t st;
static uint32_t rate_t0, rate_n0, rate_fs_set;
static uint32_t last_check;

static void cs(bool active)
{
    HAL_GPIO_WritePin(IMU_CS_GPIO_Port, IMU_CS_Pin, active ? GPIO_PIN_RESET : GPIO_PIN_SET);
}

static bool rd(uint8_t reg, uint8_t *data, uint16_t n)
{
    uint8_t r = reg | 0x80;
    cs(true);
    bool ok = HAL_SPI_Transmit(&hspi1, &r, 1, 5) == HAL_OK && HAL_SPI_Receive(&hspi1, data, n, 20) == HAL_OK;
    cs(false);
    if (!ok) st.comm_errors++;
    return ok;
}

static uint8_t rd8(uint8_t reg)
{
    uint8_t v = 0;
    rd(reg, &v, 1);
    return v;
}

static void wr8(uint8_t reg, uint8_t val)
{
    uint8_t tx[2] = { reg, val };
    cs(true);
    if (HAL_SPI_Transmit(&hspi1, tx, 2, 5) != HAL_OK) st.comm_errors++;
    cs(false);
}

bool imu_init(void)
{
    /* SPI max is 24 MHz; the CubeMX prescaler of 2 would be 42 MHz. */
    hspi1.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_8;
    HAL_SPI_Init(&hspi1);
    cs(false);
    HAL_Delay(2);

    wr8(REG_DEVICE_CONFIG, 0x01);
    HAL_Delay(2);
    st.ok = false;
    if (rd8(REG_WHO_AM_I) != WHO_AM_I_VAL) return false;

    wr8(REG_ACCEL_CONFIG0, ACCEL_CONFIG0_VAL);
    wr8(REG_FIFO_CONFIG1, FIFO_CONFIG1_VAL);
    wr8(REG_FIFO_CONFIG, FIFO_CONFIG_VAL);
    wr8(REG_PWR_MGMT0, PWR_MGMT0_VAL);
    HAL_Delay(1);
    wr8(REG_SIGNAL_PATH_RESET, 0x02);       /* flush FIFO */

    st.ok = rd8(REG_ACCEL_CONFIG0) == ACCEL_CONFIG0_VAL && rd8(REG_FIFO_CONFIG) == FIFO_CONFIG_VAL &&
            rd8(REG_FIFO_CONFIG1) == FIFO_CONFIG1_VAL && rd8(REG_PWR_MGMT0) == PWR_MGMT0_VAL;
    rd8(REG_INT_STATUS);
    rate_n0 = st.samples;
    rate_t0 = HAL_GetTick();
    return st.ok;
}

static void update_rate(cadence_t *c, uint32_t now)
{
    uint32_t n = st.samples - rate_n0, ms = now - rate_t0;
    if (n < RATE_MIN_SAMPLES || ms == 0) return;
    float r = (float)n * 1000.0f / (float)ms;
    if (r < 180.0f || r > 220.0f) return;
    st.rate_hz = r;
    uint32_t r100 = (uint32_t)(r * 100.0f + 0.5f);
    if (r100 != rate_fs_set) {
        rate_fs_set = r100;
        cadence_set_fs(c, r);
    }
}

void imu_poll(cadence_t *c, uint32_t now)
{
    if (!st.ok) {
        if (now - last_check >= 2000) {
            last_check = now;
            st.reinits++;
            imu_init();
        }
        return;
    }
    if (now - last_check >= 1000) {
        last_check = now;
        if (rd8(REG_WHO_AM_I) != WHO_AM_I_VAL) {
            st.ok = false;
            st.comm_errors++;
            return;
        }
    }

    uint8_t status = rd8(REG_INT_STATUS);
    if (status == 0xFF) {                   /* bit 7 is always 0: the bus is floating */
        st.comm_errors++;
        return;
    }
    if (status & INT_FIFO_FULL) {
        st.overflows++;
        cadence_fault(c, CAD_FAULT_GAP);
        rate_n0 = st.samples;
        rate_t0 = now;
    }

    uint8_t cnt[2];
    if (!rd(REG_FIFO_COUNTH, cnt, 2)) return;
    uint16_t bytes = (uint16_t)(cnt[0] << 8 | cnt[1]);
    if (bytes > FIFO_MAX_BYTES) {
        st.comm_errors++;
        return;
    }
    while (bytes >= IMU_PKT_BYTES) {
        uint16_t n = bytes > sizeof(fifo) ? sizeof(fifo) : bytes;
        n -= n % IMU_PKT_BYTES;
        if (!rd(REG_FIFO_DATA, fifo, n)) return;
        bytes -= n;

        imu_parse_t res;
        imu_parse_fifo(fifo, n, samples, READ_PKTS, &res);
        if (res.invalid) {
            st.invalid += res.invalid;
            cadence_fault(c, CAD_FAULT_BAD_SAMPLE);
        }
        st.clipped += res.clipped;
        for (int i = 0; i < res.samples; i++) {
            cadence_push(c, samples[i].x / IMU_LSB_PER_G, samples[i].y / IMU_LSB_PER_G, samples[i].z / IMU_LSB_PER_G);
            if (samples[i].clip) cadence_fault(c, CAD_FAULT_CLIP);   /* every window holding it is invalid */
        }
        if (res.samples) {
            st.samples += res.samples;
            st.last_ms = now;
            memcpy(st.raw, &samples[res.samples - 1], sizeof(st.raw));
        }
    }
    update_rate(c, now);
}

void imu_sleep(void)
{
    wr8(REG_PWR_MGMT0, 0x00);
    st.ok = false;
}

const imu_stats_t *imu_stats(void)
{
    return &st;
}
