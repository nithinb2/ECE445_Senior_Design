#include "bringup.h"

#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "main.h"
#include "fatfs.h"
#include "player.h"
#include "track_index.h"

extern ADC_HandleTypeDef hadc1;
extern I2C_HandleTypeDef hi2c1;
extern I2S_HandleTypeDef hi2s2;
extern SPI_HandleTypeDef hspi1;
extern UART_HandleTypeDef huart2;

#define OLED_ADDR      0x3C
#define IMU_WHO_AM_I   0x75
#define IMU_ID         0x47
#define IMU_PWR_MGMT0  0x4E
#define IMU_ACCEL_X1   0x1F
#define TONE_FRAMES    100            /* 441 Hz at 44.1 kHz */

static int fails;
static bool sd_ok;
static track_index_t idx;
static int cur_track;
static float ratio = 1.0f;
static uint8_t buf[4096] __attribute__((aligned(4)));
static int16_t tone[TONE_FRAMES * 2];

int __io_putchar(int ch)
{
    uint8_t c = (uint8_t)ch;
    HAL_UART_Transmit(&huart2, &c, 1, 10);
    return ch;
}

static void report(const char *name, bool ok, const char *detail)
{
    if (!ok) fails++;
    printf("%-8s %s  %s\r\n", name, ok ? "PASS" : "FAIL", detail);
}

static void test_clock(void)
{
    char d[64];
    snprintf(d, sizeof(d), "SYSCLK %lu Hz, device ID 0x%03lx", HAL_RCC_GetSysClockFreq(), HAL_GetDEVID());
    report("clock", HAL_RCC_GetSysClockFreq() == 84000000, d);
}

static void test_vbat(void)
{
    ADC_ChannelConfTypeDef ch = { .Channel = ADC_CHANNEL_0, .Rank = 1, .SamplingTime = ADC_SAMPLETIME_480CYCLES };
    HAL_ADC_ConfigChannel(&hadc1, &ch);

    uint32_t sum = 0;
    for (int i = 0; i < 16; i++) {
        HAL_ADC_Start(&hadc1);
        HAL_ADC_PollForConversion(&hadc1, 10);
        sum += HAL_ADC_GetValue(&hadc1);
    }
    uint32_t mv = (sum / 16) * 3300 * 2 / 4095;   /* R305/R306 halve VSYS */

    char d[48];
    snprintf(d, sizeof(d), "VSYS %lu mV", mv);
    report("vbat", mv > 3000 && mv < 5500, d);
}

static void test_buttons(void)
{
    struct { const char *name; GPIO_TypeDef *port; uint16_t pin; } b[] = {
        { "PLAY", BTN_PLAY_GPIO_Port, BTN_PLAY_Pin }, { "UP", BTN_UP_GPIO_Port, BTN_UP_Pin },
        { "DOWN", BTN_DOWN_GPIO_Port, BTN_DOWN_Pin }, { "LEFT", BTN_LEFT_GPIO_Port, BTN_LEFT_Pin },
        { "RIGHT", BTN_RIGHT_GPIO_Port, BTN_RIGHT_Pin },
    };
    char d[64] = "pressed:";
    bool none = true;
    for (unsigned i = 0; i < sizeof(b) / sizeof(b[0]); i++) {
        if (HAL_GPIO_ReadPin(b[i].port, b[i].pin) == GPIO_PIN_RESET) {
            strcat(d, " ");
            strcat(d, b[i].name);
            none = false;
        }
    }
    report("buttons", none, none ? "all released (press them later, they print)" : d);
}

static void oled_cmd(uint8_t c)
{
    HAL_I2C_Mem_Write(&hi2c1, OLED_ADDR << 1, 0x00, 1, &c, 1, 10);
}

static void test_oled(void)
{
    bool ok = HAL_I2C_IsDeviceReady(&hi2c1, OLED_ADDR << 1, 3, 20) == HAL_OK;
    if (ok) {
        static const uint8_t init[] = { 0xAE, 0xD5, 0x80, 0xA8, 0x3F, 0xD3, 0x00, 0x40, 0x8D, 0x14, 0x20, 0x00,
                                        0xA1, 0xC8, 0xDA, 0x12, 0x81, 0xCF, 0xD9, 0xF1, 0xDB, 0x40, 0xA4, 0xA6, 0xAF };
        for (unsigned i = 0; i < sizeof(init); i++) oled_cmd(init[i]);
        for (int i = 0; i < 1024; i++) buf[i] = (i % 128 < 2 || i % 128 > 125 || i < 128 || i >= 896) ? 0xFF : ((i & 8) ? 0xAA : 0x55);
        for (int i = 0; i < 1024; i += 128)
            HAL_I2C_Mem_Write(&hi2c1, OLED_ADDR << 1, 0x40, 1, &buf[i], 128, 50);
    }
    report("oled", ok, ok ? "ACK at 0x3C, screen should show a border and checkerboard" : "no ACK at 0x3C");
}

static uint8_t imu_read(uint8_t reg, uint8_t *data, uint16_t n)
{
    uint8_t r = reg | 0x80;
    HAL_GPIO_WritePin(IMU_CS_GPIO_Port, IMU_CS_Pin, GPIO_PIN_RESET);
    HAL_SPI_Transmit(&hspi1, &r, 1, 10);
    HAL_SPI_Receive(&hspi1, data, n, 10);
    HAL_GPIO_WritePin(IMU_CS_GPIO_Port, IMU_CS_Pin, GPIO_PIN_SET);
    return data[0];
}

static void imu_write(uint8_t reg, uint8_t val)
{
    uint8_t tx[2] = { reg, val };
    HAL_GPIO_WritePin(IMU_CS_GPIO_Port, IMU_CS_Pin, GPIO_PIN_RESET);
    HAL_SPI_Transmit(&hspi1, tx, 2, 10);
    HAL_GPIO_WritePin(IMU_CS_GPIO_Port, IMU_CS_Pin, GPIO_PIN_SET);
}

static void test_imu(void)
{
    /* ICM-42688-P SPI max is 24 MHz; CubeMX default prescaler 2 gives 42 MHz. */
    hspi1.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_8;
    HAL_SPI_Init(&hspi1);
    HAL_GPIO_WritePin(IMU_CS_GPIO_Port, IMU_CS_Pin, GPIO_PIN_SET);
    HAL_Delay(5);

    uint8_t id;
    imu_read(IMU_WHO_AM_I, &id, 1);
    char d[64];
    snprintf(d, sizeof(d), "WHO_AM_I 0x%02x (expect 0x%02x)", id, IMU_ID);
    report("imu", id == IMU_ID, d);
    if (id != IMU_ID) return;

    imu_write(IMU_PWR_MGMT0, 0x0F);   /* accel + gyro low-noise mode */
    HAL_Delay(50);
    uint8_t a[6];
    imu_read(IMU_ACCEL_X1, a, 6);
    int x = (int16_t)(a[0] << 8 | a[1]) * 1000 / 2048;   /* default +-16 g */
    int y = (int16_t)(a[2] << 8 | a[3]) * 1000 / 2048;
    int z = (int16_t)(a[4] << 8 | a[5]) * 1000 / 2048;
    int g = (int)sqrtf((float)(x * x + y * y + z * z));
    snprintf(d, sizeof(d), "x %d y %d z %d mg, |a| %d mg (expect ~1000)", x, y, z, g);
    report("accel", g > 800 && g < 1200, d);
}

static void load_index(void)
{
    FIL f;
    char line[96];
    size_t n = 0;
    UINT got;

    track_index_clear(&idx);
    if (f_open(&f, TRACK_INDEX_FILE, FA_READ) != FR_OK) return;
    while (f_read(&f, buf, sizeof(buf), &got) == FR_OK && got > 0) {
        for (UINT i = 0; i < got; i++) {
            if (buf[i] == '\n') {
                track_index_add_line(&idx, line, n);
                n = 0;
            } else if (n < sizeof(line)) {
                line[n++] = (char)buf[i];
            }
        }
    }
    if (n) track_index_add_line(&idx, line, n);
    f_close(&f);
}

static void test_sd(void)
{
    char d[80];
    bool present = HAL_GPIO_ReadPin(SD_DETECT_GPIO_Port, SD_DETECT_Pin) == GPIO_PIN_RESET;
    report("sd_det", present, present ? "card detected" : "no card (or detect switch not working)");

    FRESULT r = f_mount(&SDFatFS, SDPath, 1);
    snprintf(d, sizeof(d), "f_mount = %d", r);
    report("sd_mount", r == FR_OK, d);
    if (r != FR_OK) return;

    DIR dir;
    FILINFO fi;
    printf("         files:");
    if (f_opendir(&dir, "/") == FR_OK) {
        for (int i = 0; i < 12 && f_readdir(&dir, &fi) == FR_OK && fi.fname[0]; i++)
            printf(" %s", fi.fname);
        f_closedir(&dir);
    }
    printf("\r\n");

    load_index();
    snprintf(d, sizeof(d), "%d tracks in %s", idx.count, TRACK_INDEX_FILE);
    report("index", idx.count > 0, d);
    if (idx.count == 0) return;

    FIL f;
    if (f_open(&f, idx.tracks[0].file, FA_READ) != FR_OK) {
        snprintf(d, sizeof(d), "can't open %s", idx.tracks[0].file);
        report("sd_read", false, d);
        return;
    }
    uint32_t total = 0, t0 = HAL_GetTick();
    UINT got;
    while (total < 256 * 1024 && f_read(&f, buf, sizeof(buf), &got) == FR_OK && got > 0)
        total += got;
    uint32_t ms = HAL_GetTick() - t0;
    f_close(&f);
    uint32_t kbps = ms ? total / ms : 0;   /* bytes per ms = KB/s */
    snprintf(d, sizeof(d), "%lu KB in %lu ms = %lu KB/s (need 176)", total / 1024, ms, kbps);
    report("sd_read", kbps > 300, d);
    sd_ok = true;
}

static void play_tone(bool left, bool right, uint32_t ms)
{
    for (int i = 0; i < TONE_FRAMES; i++) {
        int16_t s = (int16_t)(3000.0f * sinf(6.2831853f * i / TONE_FRAMES));
        tone[2 * i] = left ? s : 0;
        tone[2 * i + 1] = right ? s : 0;
    }
    HAL_I2S_Transmit_DMA(&hi2s2, (uint16_t *)tone, TONE_FRAMES * 2);
    HAL_Delay(ms);
    HAL_I2S_DMAStop(&hi2s2);
}

static void test_audio(void)
{
    HAL_GPIO_WritePin(DAC_XSMT_GPIO_Port, DAC_XSMT_Pin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(AMP_EN_GPIO_Port, AMP_EN_Pin, GPIO_PIN_SET);
    HAL_Delay(50);
    printf("audio    441 Hz tone: left 1 s, right 1 s, both 1 s (listen)\r\n");
    play_tone(true, false, 1000);
    play_tone(false, true, 1000);
    play_tone(true, true, 1000);
    HAL_GPIO_WritePin(AMP_EN_GPIO_Port, AMP_EN_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(DAC_XSMT_GPIO_Port, DAC_XSMT_Pin, GPIO_PIN_RESET);
}

static void start_track(void)
{
    const track_t *t = &idx.tracks[cur_track];
    player_set_ratio(ratio);
    bool ok = player_play(t->file);
    printf("play     %s %s (%d BPM in index), ratio x%d.%02d\r\n", ok ? "playing" : "FAILED to open", t->file,
           (int)(t->bpm + 0.5f), (int)ratio, (int)(ratio * 100 + 0.5f) % 100);
}

void bringup_run(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    HAL_GPIO_WritePin(IMU_CS_GPIO_Port, IMU_CS_Pin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(LED_GPIO_Port, LED_Pin, GPIO_PIN_SET);
    printf("\r\n==== Team 40 bring-up ====\r\n");

    test_clock();
    test_vbat();
    test_buttons();
    test_oled();
    test_imu();
    test_sd();
    test_audio();

    printf("==== %d check(s) failed ====\r\n", fails);
    if (sd_ok) {
        printf("UP/DOWN: tempo, PLAY: pause, RIGHT: next track\r\n");
        player_init();
        start_track();
    }
}

void bringup_task(void)
{
    static uint32_t last_led, last_btn;
    static uint8_t prev = 0x1F;
    static bool paused;
    uint32_t now = HAL_GetTick();

    player_task();
    if (sd_ok && player_state() == PLAYER_ENDED) {
        cur_track = (cur_track + 1) % idx.count;
        start_track();
    }

    if (now - last_led >= (fails ? 100u : 500u)) {
        last_led = now;
        HAL_GPIO_TogglePin(LED_GPIO_Port, LED_Pin);
    }
    if (now - last_btn < 30) return;
    last_btn = now;

    uint8_t s = (HAL_GPIO_ReadPin(BTN_PLAY_GPIO_Port, BTN_PLAY_Pin) << 0) | (HAL_GPIO_ReadPin(BTN_UP_GPIO_Port, BTN_UP_Pin) << 1) |
                (HAL_GPIO_ReadPin(BTN_DOWN_GPIO_Port, BTN_DOWN_Pin) << 2) | (HAL_GPIO_ReadPin(BTN_LEFT_GPIO_Port, BTN_LEFT_Pin) << 3) |
                (HAL_GPIO_ReadPin(BTN_RIGHT_GPIO_Port, BTN_RIGHT_Pin) << 4);
    uint8_t pressed = prev & ~s;   /* high -> low */
    prev = s;
    if (!pressed) return;

    static const char *names[] = { "PLAY", "UP", "DOWN", "LEFT", "RIGHT" };
    for (int i = 0; i < 5; i++)
        if (pressed & (1 << i)) printf("button   %s\r\n", names[i]);

    if (!sd_ok) return;
    if (pressed & 0x02) ratio = fminf(ratio + 0.05f, 1.10f);
    if (pressed & 0x04) ratio = fmaxf(ratio - 0.05f, 0.90f);
    if (pressed & 0x06) {
        player_set_ratio(ratio);
        printf("ratio    x%d.%02d\r\n", (int)ratio, (int)(ratio * 100 + 0.5f) % 100);
    }
    if (pressed & 0x01) {
        paused = !paused;
        player_pause(paused);
        printf("player   %s\r\n", paused ? "paused" : "playing");
    }
    if (pressed & 0x10) {
        cur_track = (cur_track + 1) % idx.count;
        start_track();
    }
}
