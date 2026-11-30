#include "player.h"

#include <string.h>

#include "main.h"
#include "fatfs.h"
#include "wav.h"

extern I2S_HandleTypeDef hi2s2;

#define DMA_SAMPLES  (2 * PLAYER_HALF_FRAMES * WSOLA_CH)
#define READ_FRAMES  256
#define FRAME_BYTES  (WSOLA_CH * sizeof(int16_t))

static int16_t dma_buf[DMA_SAMPLES];
static int16_t read_buf[READ_FRAMES * WSOLA_CH];
static wsola_t ws;
static FIL file;
static bool file_open;
static bool mounted;
static uint32_t data_left;
static volatile uint8_t half_free;
static volatile uint32_t underruns;
static player_state_t state = PLAYER_STOPPED;
static uint32_t data_total;
static audio_fx_t fx;
static player_load_t load;

#if defined(DWT)
static void cycles_init(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}
static inline uint32_t cycles(void) { return DWT->CYCCNT; }
#else
static void cycles_init(void) {}
static inline uint32_t cycles(void) { return 0; }
#endif

static void mute(bool on)
{
    GPIO_PinState s = on ? GPIO_PIN_RESET : GPIO_PIN_SET;
    HAL_GPIO_WritePin(DAC_XSMT_GPIO_Port, DAC_XSMT_Pin, s);
    HAL_GPIO_WritePin(AMP_EN_GPIO_Port, AMP_EN_Pin, s);
}

static bool feed(void)
{
    while (!wsola_ready(&ws)) {
        size_t n = wsola_space(&ws);
        if (n > READ_FRAMES) n = READ_FRAMES;
        uint32_t bytes = n * FRAME_BYTES;
        if (bytes > data_left) bytes = data_left;
        UINT got = 0;
        if (bytes == 0 || f_read(&file, read_buf, bytes, &got) != FR_OK || got < FRAME_BYTES)
            return false;
        data_left -= got;
        wsola_write(&ws, read_buf, got / FRAME_BYTES);
    }
    return true;
}

static void fill_half(int16_t *dst)
{
    uint32_t c0 = cycles();
    for (int h = 0; h < PLAYER_HALF_FRAMES / WSOLA_HOP; h++) {
        int16_t *out = dst + h * WSOLA_HOP * WSOLA_CH;
        if (state == PLAYER_PLAYING && feed()) {
            wsola_process(&ws, out);
            fx_process(&fx, out, WSOLA_HOP);
        } else {
            memset(out, 0, WSOLA_HOP * FRAME_BYTES);
            if (state == PLAYER_PLAYING) state = PLAYER_ENDED;
        }
    }
    uint32_t dc = cycles() - c0;
    load.fills++;
    load.busy_cycles += dc;
    if (dc > load.max_cycles) load.max_cycles = dc;
}

bool player_init(void)
{
    mute(true);
    wsola_init(&ws);
    fx_init(&fx, 44100.0f);
    cycles_init();
    player_mount();

    memset(dma_buf, 0, sizeof(dma_buf));
    if (HAL_I2S_Transmit_DMA(&hi2s2, (uint16_t *)dma_buf, DMA_SAMPLES) != HAL_OK)
        return false;
    return mounted;
}

bool player_mount(void)
{
    mounted = f_mount(&SDFatFS, SDPath, 1) == FR_OK;
    return mounted;
}

bool player_play(const char *name)
{
    uint8_t hdr[WAV_HEADER_READ];
    wav_info_t info;
    UINT got;

    player_stop();
    if (!mounted || f_open(&file, name, FA_READ) != FR_OK)
        return false;
    file_open = true;

    if (f_read(&file, hdr, sizeof(hdr), &got) != FR_OK || !wav_parse_header(hdr, got, &info) ||
        !wav_is_playable(&info) || f_lseek(&file, info.data_offset) != FR_OK) {
        player_stop();
        return false;
    }

    data_left = data_total = info.data_bytes;
    wsola_reset(&ws);
    fx_reset(&fx);
    state = PLAYER_PLAYING;
    mute(false);
    return true;
}

void player_stop(void)
{
    mute(true);
    state = PLAYER_STOPPED;
    if (file_open) {
        f_close(&file);
        file_open = false;
    }
}

void player_pause(bool pause)
{
    if (pause && state == PLAYER_PLAYING) {
        mute(true);
        state = PLAYER_PAUSED;
    } else if (!pause && state == PLAYER_PAUSED) {
        state = PLAYER_PLAYING;
        mute(false);
    }
}

void player_set_ratio(float ratio)
{
    wsola_set_ratio(&ws, ratio);
}

player_state_t player_state(void)
{
    return state;
}

bool player_mounted(void)
{
    return mounted;
}

audio_fx_t *player_fx(void)
{
    return &fx;
}

float player_position_s(void)
{
    return (float)(data_total - data_left) / (44100.0f * FRAME_BYTES);
}

float player_duration_s(void)
{
    return (float)data_total / (44100.0f * FRAME_BYTES);
}

uint32_t player_underruns(void)
{
    return underruns;
}

const player_load_t *player_load(void)
{
    return &load;
}

void player_reset_stats(void)
{
    underruns = 0;
    memset(&load, 0, sizeof(load));
}

static void done(uint8_t bit)
{
    __disable_irq();
    half_free &= (uint8_t)~bit;
    __enable_irq();
}

/* A half's flag is cleared only once it is refilled, so the DMA callbacks can see a late refill. */
void player_task(void)
{
    uint8_t f = half_free;
    if (f & 1) { fill_half(dma_buf); done(1); }
    if (f & 2) { fill_half(dma_buf + DMA_SAMPLES / 2); done(2); }
}

/* A half that is still waiting for data when the DMA comes back around to it is an underrun. */
void HAL_I2S_TxHalfCpltCallback(I2S_HandleTypeDef *hi2s)
{
    if (hi2s != &hi2s2) return;
    if (half_free & 2) underruns++;
    half_free |= 1;
}

void HAL_I2S_TxCpltCallback(I2S_HandleTypeDef *hi2s)
{
    if (hi2s != &hi2s2) return;
    if (half_free & 1) underruns++;
    half_free |= 2;
}
