#include "bringup.h"

#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "main.h"
#include "console.h"
#include "fatfs.h"
#include "gfx.h"
#include "oled.h"
#include "player.h"
#include "track_index.h"

extern ADC_HandleTypeDef hadc1;
extern I2C_HandleTypeDef hi2c1;
extern I2S_HandleTypeDef hi2s2;
extern SPI_HandleTypeDef hspi1;
extern SD_HandleTypeDef hsd;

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

/* Everything is also shown on the OLED, so the board can be checked without a UART adapter. */
static struct { const char *name; bool ok; const char *value; } results[12];
static int n_results;
static char detail_line[24];
static int imu_mg = -1;
static uint8_t imu_live_id, imu_live_r1, imu_live_r2;
static const char *last_button = "-";

static void screen(const char *status)
{
    if (!oled_ok()) return;
    gfx_t *g = oled_fb();
    char s[32];
    gfx_clear(g);
    if (status) snprintf(s, sizeof(s), "BRING-UP: %s", status);
    else if (fails) snprintf(s, sizeof(s), "BRING-UP  %d FAIL", fails);
    else snprintf(s, sizeof(s), "BRING-UP  ALL PASS");
    gfx_text(g, 0, 0, s);
    gfx_hline(g, 0, 127, 9);
    for (int i = 0; i < n_results; i++) {
        snprintf(s, sizeof(s), "%-5s %s", results[i].name,
                 results[i].value ? results[i].value : results[i].ok ? "ok" : "FAIL");
        int x = (i % 2) * 66, y = 12 + (i / 2) * 8;
        gfx_text(g, x, y, s);
        if (!results[i].ok) gfx_invert(g, x + 35, y - 1, 25, 9);
    }
    gfx_text(g, 0, 48, detail_line);
    if (!status) {
        if (imu_mg >= 0)
            snprintf(s, sizeof(s), "%4dmg %-5s x%d.%02d", imu_mg, last_button, (int)ratio, (int)(ratio * 100 + 0.5f) % 100);
        else      /* IMU not answering: live WHO_AM_I so rework can be checked without a reset */
            snprintf(s, sizeof(s), "id %02x %02x %02x %s", imu_live_id, imu_live_r1, imu_live_r2, last_button);
        gfx_text(g, 0, 57, s);
    }
    oled_commit();
}

static void screen_now(const char *status)
{
    screen(status);
    while (oled_ok() && oled_busy()) oled_task();
}

static void report(const char *name, bool ok, const char *detail)
{
    if (!ok) fails++;
    printf("%-8s %s  %s\r\n", name, ok ? "PASS" : "FAIL", detail);
    if (n_results < 12) {
        results[n_results].name = name;
        results[n_results].value = NULL;
        results[n_results++].ok = ok;
    }
    screen_now("...");
}

/* Shown on the grid as "name value", never counted as a failure. */
static void report_info(const char *name, const char *value, const char *detail)
{
    printf("%-8s %s  %s\r\n", name, value, detail);
    if (n_results < 12) {
        results[n_results].name = name;
        results[n_results].value = value;
        results[n_results++].ok = true;
    }
    screen_now("...");
}

static void test_clock(void)
{
    char d[80];
    snprintf(d, sizeof(d), "SYSCLK %lu Hz from %s, device ID 0x%03lx", HAL_RCC_GetSysClockFreq(),
             clock_on_hsi ? "internal oscillator (crystal didn't start)" : "crystal", HAL_GetDEVID());
    /* Information only: everything we use runs the same on either clock. */
    report_info("clock", clock_on_hsi ? "int" : "xtal", d);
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
    char d[64] = "held at startup:";
    const char *held = NULL;      /* shown on the OLED in place of "btns" */
    for (unsigned i = 0; i < sizeof(b) / sizeof(b[0]); i++) {
        if (HAL_GPIO_ReadPin(b[i].port, b[i].pin) == GPIO_PIN_RESET) {
            strcat(d, " ");
            strcat(d, b[i].name);
            if (!held) held = b[i].name;
        }
    }
    report(held ? held : "btns", !held, held ? d : "all released (press them, they print)");
}

static void test_oled(void)
{
    bool ok = oled_init();
    report("oled", ok, ok ? "ACK at 0x3C, results also show on the screen" : "no ACK at 0x3C");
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

/* ---- IMU over bit-banged I2C (CS held high): tells a dead or wrong chip apart from an SPI wiring fault.
   SCL = SCK pad 13 (PA5), SDA = MOSI pad 14 (PA7), AD0 = MISO pad 1 (PA6, pulled up so address 0x69). */
#define SCL_PIN GPIO_PIN_5
#define SDA_PIN GPIO_PIN_7

static void i2c_delay(void) { for (volatile int i = 0; i < 150; i++); }   /* ~5 us half period at 84 MHz */
static void scl(int v) { HAL_GPIO_WritePin(GPIOA, SCL_PIN, v ? GPIO_PIN_SET : GPIO_PIN_RESET); i2c_delay(); }
static void sda(int v) { HAL_GPIO_WritePin(GPIOA, SDA_PIN, v ? GPIO_PIN_SET : GPIO_PIN_RESET); i2c_delay(); }
static int sda_in(void) { return HAL_GPIO_ReadPin(GPIOA, SDA_PIN) == GPIO_PIN_SET; }

static void i2c_start(void) { sda(1); scl(1); sda(0); scl(0); }
static void i2c_stop(void) { sda(0); scl(1); sda(1); }

static bool i2c_write(uint8_t b)
{
    for (int i = 7; i >= 0; i--) { sda((b >> i) & 1); scl(1); scl(0); }
    sda(1);
    scl(1);
    bool ack = !sda_in();
    scl(0);
    return ack;
}

static uint8_t i2c_read_nack(void)
{
    uint8_t b = 0;
    sda(1);
    for (int i = 0; i < 8; i++) { scl(1); b = (uint8_t)(b << 1 | sda_in()); scl(0); }
    sda(1); scl(1); scl(0);     /* NACK: last byte */
    return b;
}

static int scl_in(void) { return HAL_GPIO_ReadPin(GPIOA, SCL_PIN) == GPIO_PIN_SET; }
static char i2c_idle[8];    /* line levels with everything released: "hh" is healthy */

/* Returns the address that answered (0 if none) and the WHO_AM_I it gave. */
static uint8_t imu_i2c_probe(uint8_t *who)
{
    GPIO_InitTypeDef g = { .Pin = SCL_PIN | SDA_PIN, .Mode = GPIO_MODE_OUTPUT_OD, .Pull = GPIO_PULLUP,
                           .Speed = GPIO_SPEED_FREQ_LOW };
    HAL_GPIO_WritePin(GPIOA, SCL_PIN | SDA_PIN, GPIO_PIN_SET);
    HAL_GPIO_Init(GPIOA, &g);
    GPIO_InitTypeDef ad0 = { .Pin = GPIO_PIN_6, .Mode = GPIO_MODE_INPUT, .Pull = GPIO_PULLUP };
    HAL_GPIO_Init(GPIOA, &ad0);
    HAL_GPIO_WritePin(IMU_CS_GPIO_Port, IMU_CS_Pin, GPIO_PIN_SET);
    HAL_Delay(2);

    /* Idle levels before any traffic. SDA low here means the line is held down, so any "answer" is fake. */
    snprintf(i2c_idle, sizeof(i2c_idle), "%c%c", scl_in() ? 'h' : 'L', sda_in() ? 'h' : 'L');
    if (!sda_in()) {                      /* standard recovery: clock until the device lets go */
        for (int i = 0; i < 9 && !sda_in(); i++) { scl(0); scl(1); }
        i2c_stop();
    }

    uint8_t found = 0;
    *who = 0;
    for (uint8_t addr = 0x68; addr <= 0x69 && !found; addr++) {
        i2c_start();
        if (i2c_write((uint8_t)(addr << 1)) && i2c_write(IMU_WHO_AM_I)) {
            i2c_start();
            if (i2c_write((uint8_t)(addr << 1 | 1))) {
                *who = i2c_read_nack();
                found = addr;
            }
        }
        i2c_stop();
    }

    /* Hand the pins back to SPI1. */
    GPIO_InitTypeDef spi = { .Pin = SCL_PIN | SDA_PIN, .Mode = GPIO_MODE_AF_PP, .Pull = GPIO_NOPULL,
                             .Speed = GPIO_SPEED_FREQ_VERY_HIGH, .Alternate = GPIO_AF5_SPI1 };
    HAL_GPIO_Init(GPIOA, &spi);
    return found;
}

static void test_imu(void)
{
    /* I2C first: the chip only stays in I2C mode until it sees SPI traffic. */
    uint8_t who, addr = imu_i2c_probe(&who);
    char d2[64];
    if (addr) snprintf(d2, sizeof(d2), "I2C: answers at 0x%02x, WHO_AM_I 0x%02x (expect 0x47), idle %s", addr, who, i2c_idle);
    else snprintf(d2, sizeof(d2), "I2C: no answer at 0x68/0x69, idle %s", i2c_idle);
    printf("i2c      %s\r\n", d2);     /* shown on the OLED detail line, not the grid */
    char i2c_note[20];
    if (addr) snprintf(i2c_note, sizeof(i2c_note), " i2c%02x %s", who, i2c_idle);
    else snprintf(i2c_note, sizeof(i2c_note), " i2c-- %s", i2c_idle);
    /* ICM-42688-P SPI max is 24 MHz; CubeMX default prescaler 2 gives 42 MHz. */
    hspi1.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_64;   /* 1.3 MHz: rules out signal integrity */
    HAL_SPI_Init(&hspi1);
    /* Weak pull-up on MISO: a silent IMU then reads ff, while 00 means something actively drives the line low. */
    GPIO_InitTypeDef miso = { .Pin = GPIO_PIN_6, .Mode = GPIO_MODE_AF_PP, .Pull = GPIO_PULLUP,
                              .Speed = GPIO_SPEED_FREQ_VERY_HIGH, .Alternate = GPIO_AF5_SPI1 };
    HAL_GPIO_Init(GPIOA, &miso);
    HAL_GPIO_WritePin(IMU_CS_GPIO_Port, IMU_CS_Pin, GPIO_PIN_SET);
    HAL_Delay(5);

    uint8_t id;
    imu_read(IMU_WHO_AM_I, &id, 1);
    char d[64];
    snprintf(d, sizeof(d), "WHO_AM_I 0x%02x (expect 0x%02x)", id, IMU_ID);
    snprintf(detail_line, sizeof(detail_line), "imu id %02x%.12s", id, i2c_note);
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
    imu_mg = g;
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
    report("sddet", present, present ? "card detected" : "no card (or detect switch not working)");

    FRESULT r = f_mount(&SDFatFS, SDPath, 1);
    snprintf(d, sizeof(d), "f_mount = %d, SD error 0x%lx", r, (unsigned long)hsd.ErrorCode);
    report("mount", r == FR_OK, d);
    if (r != FR_OK) {
        size_t n = strlen(detail_line);
        snprintf(detail_line + n, sizeof(detail_line) - n, " mnt%d e%lx", r, (unsigned long)hsd.ErrorCode);
        screen_now("...");
        return;
    }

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
        report("read", false, d);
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
    snprintf(detail_line + strlen(detail_line), sizeof(detail_line) - strlen(detail_line), " %dtrk %luKB/s",
             idx.count, (unsigned long)kbps);
    report("read", kbps > 300, d);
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
    printf("audio    441 Hz tone: left 3 s, right 3 s, both 3 s (listen)\r\n");
    screen_now("audio LEFT");
    play_tone(true, false, 3000);
    screen_now("audio RIGHT");
    play_tone(false, true, 3000);
    screen_now("audio BOTH");
    play_tone(true, true, 3000);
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
    console_init();
    HAL_GPIO_WritePin(IMU_CS_GPIO_Port, IMU_CS_Pin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(LED_GPIO_Port, LED_Pin, GPIO_PIN_SET);
    printf("\r\n==== Team 40 bring-up ====\r\n");

    test_oled();
    test_clock();
    test_vbat();
    test_buttons();
    test_imu();
    test_sd();
    screen_now("audio");
    test_audio();

    printf("==== %d check(s) failed ====\r\n", fails);
    screen_now(NULL);
    if (sd_ok) {
        printf("UP/DOWN: tempo, PLAY: pause, RIGHT: next track\r\n");
        player_init();
        start_track();
    }
}

void bringup_task(void)
{
    static uint32_t last_led, last_btn, last_screen;
    static uint8_t prev = 0x1F;
    static bool paused;
    uint32_t now = HAL_GetTick();

    player_task();
    oled_task();
    if (sd_ok && player_state() == PLAYER_ENDED) {
        cur_track = (cur_track + 1) % idx.count;
        start_track();
    }
    if (now - last_screen >= 300) {         /* live accel and last button on the bottom line */
        last_screen = now;
        if (imu_mg >= 0) {
            uint8_t a[6];
            imu_read(IMU_ACCEL_X1, a, 6);
            int x = (int16_t)(a[0] << 8 | a[1]) * 1000 / 2048;
            int y = (int16_t)(a[2] << 8 | a[3]) * 1000 / 2048;
            int z = (int16_t)(a[4] << 8 | a[5]) * 1000 / 2048;
            imu_mg = (int)sqrtf((float)(x * x + y * y + z * z));
        } else {
            imu_read(IMU_WHO_AM_I, &imu_live_id, 1);
            imu_read(0x4F, &imu_live_r1, 1);      /* GYRO_CONFIG0, resets to 06 */
            imu_read(0x4C, &imu_live_r2, 1);      /* INTF_CONFIG0, resets to 30 */
            if (imu_live_id == IMU_ID) {
                imu_write(IMU_PWR_MGMT0, 0x0F);
                imu_mg = 0;
            }
        }
        screen(NULL);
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
        if (pressed & (1 << i)) {
            printf("button   %s\r\n", names[i]);
            last_button = names[i];
        }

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
