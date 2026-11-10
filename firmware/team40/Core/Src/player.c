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
static player_state_t state = PLAYER_STOPPED;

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
    for (int h = 0; h < PLAYER_HALF_FRAMES / WSOLA_HOP; h++) {
        int16_t *out = dst + h * WSOLA_HOP * WSOLA_CH;
        if (state == PLAYER_PLAYING && feed()) {
            wsola_process(&ws, out);
        } else {
            memset(out, 0, WSOLA_HOP * FRAME_BYTES);
            if (state == PLAYER_PLAYING) state = PLAYER_ENDED;
        }
    }
}

bool player_init(void)
{
    mute(true);
    wsola_init(&ws);
    mounted = f_mount(&SDFatFS, SDPath, 1) == FR_OK;

    memset(dma_buf, 0, sizeof(dma_buf));
    if (HAL_I2S_Transmit_DMA(&hi2s2, (uint16_t *)dma_buf, DMA_SAMPLES) != HAL_OK)
        return false;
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

    data_left = info.data_bytes;
    wsola_reset(&ws);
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

void player_task(void)
{
    __disable_irq();
    uint8_t f = half_free;
    half_free = 0;
    __enable_irq();

    if (f & 1) fill_half(dma_buf);
    if (f & 2) fill_half(dma_buf + DMA_SAMPLES / 2);
}

void HAL_I2S_TxHalfCpltCallback(I2S_HandleTypeDef *hi2s)
{
    if (hi2s == &hi2s2) half_free |= 1;
}

void HAL_I2S_TxCpltCallback(I2S_HandleTypeDef *hi2s)
{
    if (hi2s == &hi2s2) half_free |= 2;
}
