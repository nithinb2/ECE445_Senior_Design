/* imu.c against a simulated ICM-42688-P on SPI: register map, soft reset, FIFO in stream mode,
   overflow flag, and a sensor clock that can run off-nominal. Accelerations come from the runner model. */
#include <math.h>
#include <stdbool.h>
#include <string.h>

#include "cadence.h"
#include "imu.h"
#include "main.h"
#include "test.h"

SPI_HandleTypeDef hspi1;

static struct {
    uint8_t reg[128];
    uint8_t fifo[2048];
    int head, count;              /* bytes */
    bool cs, have_addr, read;
    uint8_t addr;
    bool dead;                    /* SPI wires broken: MISO reads 0xFF */
    double fs;                    /* actual output data rate */
    double next_sample_ms;
    float spm;
    int clip_next;
} imu;

static uint32_t tick;

static void sensor_reset(void)
{
    memset(imu.reg, 0, sizeof(imu.reg));
    imu.reg[0x75] = 0x47;
    imu.reg[0x16] = 0x00;
    imu.reg[0x50] = 0x06;
    imu.head = imu.count = 0;
}

static void push_byte(uint8_t b)
{
    if (imu.count == (int)sizeof(imu.fifo)) {     /* stream mode: drop the oldest, flag overflow */
        imu.head = (imu.head + 1) % (int)sizeof(imu.fifo);
        imu.count--;
        imu.reg[0x2D] |= 0x02;
    }
    imu.fifo[(imu.head + imu.count) % (int)sizeof(imu.fifo)] = b;
    imu.count++;
}

static void sensor_run(uint32_t now)
{
    bool on = (imu.reg[0x4E] & 0x03) == 0x03 && (imu.reg[0x16] & 0xC0) == 0x40 && (imu.reg[0x5F] & 0x01);
    while (imu.next_sample_ms <= now) {
        imu.next_sample_ms += 1000.0 / imu.fs;
        if (!on) continue;
        float a[3];
        runner_sample((float)imu.fs, imu.spm, a);
        int16_t v[3];
        for (int i = 0; i < 3; i++) {
            float r = a[i] * 2048.0f;
            v[i] = (int16_t)(r > 32767 ? 32767 : r < -32767 ? -32767 : r);
        }
        if (imu.clip_next) {
            v[2] = 32767;
            imu.clip_next--;
        }
        push_byte(0x40);
        for (int i = 0; i < 3; i++) {
            push_byte((uint8_t)(v[i] >> 8));
            push_byte((uint8_t)v[i]);
        }
        push_byte(30);
    }
}

void sim_imu_cs(bool selected)
{
    imu.cs = selected;
    imu.have_addr = false;
}

static uint8_t read_reg(uint8_t a)
{
    if (a == 0x30) {
        if (!imu.count) return 0x80;
        uint8_t b = imu.fifo[imu.head];
        imu.head = (imu.head + 1) % (int)sizeof(imu.fifo);
        imu.count--;
        return b;
    }
    if (a == 0x2E) return (uint8_t)(imu.count >> 8);
    if (a == 0x2F) return (uint8_t)imu.count;
    uint8_t v = imu.reg[a];
    if (a == 0x2D) imu.reg[0x2D] = 0;     /* clear on read */
    return v;
}

static void write_reg(uint8_t a, uint8_t v)
{
    if (a == 0x11 && (v & 1)) {
        sensor_reset();
        return;
    }
    if (a == 0x4B && (v & 0x02)) {
        imu.head = imu.count = 0;
        return;
    }
    imu.reg[a] = v;
}

HAL_StatusTypeDef HAL_SPI_Init(SPI_HandleTypeDef *h) { (void)h; return HAL_OK; }

HAL_StatusTypeDef HAL_SPI_Transmit(SPI_HandleTypeDef *h, uint8_t *d, uint16_t n, uint32_t t)
{
    (void)h; (void)t;
    if (!imu.cs || imu.dead) return HAL_OK;
    for (int i = 0; i < n; i++) {
        if (!imu.have_addr) {
            imu.addr = d[i] & 0x7F;
            imu.read = d[i] & 0x80;
            imu.have_addr = true;
        } else if (!imu.read) {
            write_reg(imu.addr++, d[i]);
        }
    }
    return HAL_OK;
}

HAL_StatusTypeDef HAL_SPI_Receive(SPI_HandleTypeDef *h, uint8_t *d, uint16_t n, uint32_t t)
{
    (void)h; (void)t;
    sensor_run(tick);
    for (int i = 0; i < n; i++) {
        if (imu.dead || !imu.cs) {
            d[i] = 0xFF;
            continue;
        }
        d[i] = read_reg(imu.addr);
        if (imu.addr != 0x30) imu.addr++;
    }
    return HAL_OK;
}

uint32_t HAL_GetTick(void) { return tick; }
void HAL_Delay(uint32_t ms) { tick += ms; }

/* Main-loop timing as in app.c: poll every 20 ms, cadence every 250 ms. */
static cadence_t cad;
static uint32_t t_cad;
static int checks, bad;

static void run_ms(uint32_t ms, float expect, bool check)
{
    for (uint32_t end = tick + ms; tick < end;) {
        tick += 20;
        imu_poll(&cad, tick);
        if (tick - t_cad >= 250) {
            t_cad = tick;
            cadence_update(&cad, tick, imu_stats()->last_ms);
            if (check) {
                checks++;
                if (!cadence_valid(&cad) || fabsf(cadence_spm(&cad) - expect) > 1.0f) bad++;
            }
        }
    }
}

static uint32_t time_to_invalid(void)
{
    uint32_t t0 = tick;
    while (tick - t0 < 3000) {
        run_ms(20, 0, false);
        if (!cadence_valid(&cad)) return tick - t0;
    }
    return 9999;
}

void test_imu_sim(void)
{
    sensor_reset();
    imu.fs = 200.0;
    imu.spm = 170.0f;
    tick = 100;
    imu.next_sample_ms = tick;

    CHECK(imu_init(), "imu_init");
    CHECK(hspi1.Init.BaudRatePrescaler == SPI_BAUDRATEPRESCALER_8, "SPI slowed to 10.5 MHz");
    CHECK(imu.reg[0x50] == 0x07 && imu.reg[0x16] == 0x40 && imu.reg[0x5F] == 0x01 && imu.reg[0x4E] == 0x03,
          "registers: accel %02x fifo %02x fifo1 %02x pwr %02x", imu.reg[0x50], imu.reg[0x16], imu.reg[0x5F], imu.reg[0x4E]);
    cadence_init(&cad, CAD_FS_NOMINAL);
    t_cad = tick;

    run_ms(6000, 0, false);
    checks = bad = 0;
    run_ms(20000, 170.0f, true);
    CHECK(bad == 0, "IMU -> cadence at 170 spm: %d of %d updates off by >1 spm", bad, checks);
    CHECK(imu_stats()->samples > 5000 && imu_stats()->overflows == 0, "samples %u overflows %u",
          (unsigned)imu_stats()->samples, (unsigned)imu_stats()->overflows);

    /* Sensor clock 1.5 % fast: the measured rate corrects the cadence. */
    imu.fs = 203.0;
    imu_init();
    cadence_init(&cad, CAD_FS_NOMINAL);
    run_ms(16000, 0, false);
    CHECK(fabsf(imu_stats()->rate_hz - 203.0f) < 0.3f, "measured rate %.2f Hz", imu_stats()->rate_hz);
    checks = bad = 0;
    run_ms(10000, 170.0f, true);
    CHECK(bad == 0, "fast sensor clock corrected: %d of %d off", bad, checks);
    printf("imu sim: 170 spm through the SPI/FIFO path, sensor at 203 Hz measured as %.2f Hz\n", imu_stats()->rate_hz);

    /* Main loop stalls 1.5 s: FIFO overflows, the window is thrown away and recovers. */
    uint32_t ov = imu_stats()->overflows;
    tick += 1500;
    run_ms(500, 0, false);
    CHECK(imu_stats()->overflows == ov + 1, "overflow detected");
    CHECK(!cadence_valid(&cad), "window with lost samples is invalid");
    run_ms(5000, 0, false);
    CHECK(cadence_valid(&cad), "valid again after a clean window");

    /* A full-scale sample. */
    imu.clip_next = 1;
    run_ms(100, 0, false);
    CHECK(!cadence_valid(&cad) && imu_stats()->clipped == 1, "clipped sample invalidates");
    run_ms(4500, 0, false);
    CHECK(cadence_valid(&cad), "recovers after clipping");

    /* Wires come loose: invalid within 1 s, then the driver re-initializes once they're back. */
    imu.dead = true;
    uint32_t dt = time_to_invalid();
    CHECK(dt <= 1000, "sensor lost: invalid after %u ms", (unsigned)dt);
    run_ms(1500, 0, false);
    CHECK(!imu_stats()->ok, "driver notices WHO_AM_I is gone");
    imu.dead = false;
    sensor_reset();                     /* it lost power too */
    run_ms(3000, 0, false);
    CHECK(imu_stats()->ok && imu_stats()->reinits >= 1, "re-initialized");
    run_ms(5000, 0, false);
    CHECK(cadence_valid(&cad) && fabsf(cadence_spm(&cad) - 170.0f) <= 1.0f, "cadence back: %.1f", cadence_spm(&cad));
}
