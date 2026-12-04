#include "replay.h"

#include <string.h>

#include "fatfs.h"

#define SAMPLE_BYTES   6u
#define CHUNK_SAMPLES  100u          /* one read per 0.5 s of data */
#define MAX_BEHIND     REPLAY_HZ     /* more than 1 s behind: skip ahead instead of catching up */

static FIL file;
static bool is_open;
static uint8_t buf[CHUNK_SAMPLES * SAMPLE_BYTES];
static uint32_t buf_n, buf_i;        /* samples in buf, next sample */
static uint32_t total, pos;          /* samples in the file, position in it */
static uint32_t start_ms, pushed, last_ms;
static bool paused;
static uint32_t paused_at;

bool replay_open(uint32_t now_ms)
{
    replay_close();
    if (f_open(&file, REPLAY_FILE, FA_READ) != FR_OK) return false;
    total = (uint32_t)(f_size(&file) / SAMPLE_BYTES);
    if (total == 0) {
        f_close(&file);
        return false;
    }
    is_open = true;
    buf_n = buf_i = pos = pushed = 0;
    start_ms = last_ms = now_ms;
    paused = false;
    return true;
}

void replay_pause(uint32_t now_ms)
{
    if (paused) return;
    paused = true;
    paused_at = now_ms;
}

void replay_resume(uint32_t now_ms)
{
    if (!paused) return;
    paused = false;
    start_ms += now_ms - paused_at;       /* the clock skips the pause: the next sample is the one after */
    last_ms = now_ms;
}

bool replay_restart(uint32_t now_ms)
{
    if (!is_open) return replay_open(now_ms);
    if (f_lseek(&file, 0) != FR_OK) {
        replay_close();
        return false;
    }
    buf_n = buf_i = pos = pushed = 0;
    start_ms = last_ms = now_ms;
    paused = false;
    return true;
}

void replay_close(void)
{
    if (is_open) f_close(&file);
    is_open = false;
}

/* Next sample from the file, wrapping at the end. */
static bool next(int16_t v[3])
{
    if (buf_i == buf_n) {
        if (pos == total && f_lseek(&file, 0) == FR_OK) pos = 0;
        UINT got = 0;
        uint32_t want = total - pos < CHUNK_SAMPLES ? total - pos : CHUNK_SAMPLES;
        if (f_read(&file, buf, want * SAMPLE_BYTES, &got) != FR_OK || got < SAMPLE_BYTES) return false;
        buf_n = got / SAMPLE_BYTES;
        buf_i = 0;
    }
    const uint8_t *p = buf + buf_i++ * SAMPLE_BYTES;
    for (int i = 0; i < 3; i++) v[i] = (int16_t)(p[2 * i] | p[2 * i + 1] << 8);
    pos++;
    return true;
}

void replay_poll(cadence_t *c, uint32_t now_ms)
{
    if (!is_open || paused) return;
    uint32_t due = (uint32_t)((uint64_t)(now_ms - start_ms) * REPLAY_HZ / 1000u);
    if (due - pushed > MAX_BEHIND) {         /* the main loop stalled: drop the backlog */
        pushed = due;
        cadence_fault(c, CAD_FAULT_GAP);
    }
    while (pushed < due) {
        int16_t v[3];
        if (!next(v)) {                       /* read error: the app reopens the file */
            replay_close();
            return;
        }
        bool clip = false;
        for (int i = 0; i < 3; i++) clip |= v[i] >= 32767 || v[i] <= -32767;
        if (clip) cadence_fault(c, CAD_FAULT_CLIP);
        cadence_push(c, v[0] / 2048.0f, v[1] / 2048.0f, v[2] / 2048.0f);
        pushed++;
        last_ms = now_ms;
    }
}

bool replay_ok(void) { return is_open; }
bool replay_paused(void) { return paused; }
uint32_t replay_last_ms(void) { return last_ms; }
float replay_pos_s(void) { return (float)pos / REPLAY_HZ; }
float replay_len_s(void) { return (float)total / REPLAY_HZ; }
