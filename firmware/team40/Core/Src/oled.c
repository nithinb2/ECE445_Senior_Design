#include "oled.h"

#include <string.h>

#include "main.h"

extern I2C_HandleTypeDef hi2c1;

#define CHUNKS (GFX_W * GFX_H / 8 / OLED_CHUNK)

static gfx_t fb;
static uint8_t sent[sizeof(fb.px)];
static uint8_t pending[sizeof(fb.px)];
static bool ok, dirty;
static int next_chunk;

static bool cmds(const uint8_t *c, uint16_t n)
{
    return HAL_I2C_Mem_Write(&hi2c1, OLED_ADDR << 1, 0x00, 1, (uint8_t *)c, n, 5) == HAL_OK;
}

bool oled_init(void)
{
    if (hi2c1.Init.ClockSpeed != OLED_I2C_HZ) {
        hi2c1.Init.ClockSpeed = OLED_I2C_HZ;
        HAL_I2C_Init(&hi2c1);
    }
    ok = HAL_I2C_IsDeviceReady(&hi2c1, OLED_ADDR << 1, 3, 10) == HAL_OK;
    if (!ok) return false;

    static const uint8_t init[] = {
        0xAE, 0xD5, 0x80, 0xA8, 0x3F, 0xD3, 0x00, 0x40, 0x8D, 0x14,
        0x20, 0x02,                     /* page addressing: works on SSD1306 and SH1106 */
        0xA1, 0xC8, 0xDA, 0x12, 0x81, 0x8F, 0xD9, 0xF1, 0xDB, 0x40, 0xA4, 0xA6, 0xAF,
    };
    ok = cmds(init, sizeof(init));
    gfx_clear(&fb);
    memset(pending, 0, sizeof(pending));
    memset(sent, 0, sizeof(sent));
    for (int p = 0; ok && p < GFX_H / 8; p++) {     /* blank the display RAM once, at boot */
        uint8_t c[3] = { (uint8_t)(0xB0 | p), OLED_COL_OFFSET & 0x0F, 0x10 | (OLED_COL_OFFSET >> 4) };
        ok = cmds(c, 3) && HAL_I2C_Mem_Write(&hi2c1, OLED_ADDR << 1, 0x40, 1, sent, GFX_W, 20) == HAL_OK;
    }
    dirty = false;
    next_chunk = 0;
    return ok;
}

bool oled_ok(void)
{
    return ok;
}

gfx_t *oled_fb(void)
{
    return &fb;
}

void oled_commit(void)
{
    memcpy(pending, fb.px, sizeof(pending));
    dirty = true;
}

bool oled_busy(void)
{
    return dirty;
}

void oled_task(void)
{
    if (!ok || !dirty) return;
    for (int n = 0; n < CHUNKS; n++, next_chunk = (next_chunk + 1) % CHUNKS) {
        int off = next_chunk * OLED_CHUNK;
        if (memcmp(&pending[off], &sent[off], OLED_CHUNK) == 0) continue;

        int page = off / GFX_W, col = off % GFX_W + OLED_COL_OFFSET;
        uint8_t c[3] = { (uint8_t)(0xB0 | page), (uint8_t)(col & 0x0F), (uint8_t)(0x10 | (col >> 4)) };
        if (!cmds(c, 3) || HAL_I2C_Mem_Write(&hi2c1, OLED_ADDR << 1, 0x40, 1, &pending[off], OLED_CHUNK, 5) != HAL_OK) {
            ok = false;     /* stop trying; oled_init() again to recover */
            return;
        }
        memcpy(&sent[off], &pending[off], OLED_CHUNK);
        next_chunk = (next_chunk + 1) % CHUNKS;
        return;
    }
    dirty = false;
}

void oled_power(bool on)
{
    uint8_t c = on ? 0xAF : 0xAE;
    if (ok) cmds(&c, 1);
}
