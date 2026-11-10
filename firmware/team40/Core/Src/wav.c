#include "wav.h"

#include <string.h>

static uint32_t rd32(const uint8_t *p) { return p[0] | (p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }
static uint16_t rd16(const uint8_t *p) { return (uint16_t)(p[0] | (p[1] << 8)); }

bool wav_parse_header(const uint8_t *buf, size_t len, wav_info_t *info)
{
    if (len < 12 || memcmp(buf, "RIFF", 4) != 0 || memcmp(buf + 8, "WAVE", 4) != 0)
        return false;

    bool have_fmt = false;
    size_t pos = 12;
    while (pos + 8 <= len) {
        const uint8_t *chunk = buf + pos;
        uint32_t size = rd32(chunk + 4);
        if (memcmp(chunk, "fmt ", 4) == 0 && pos + 8 + 16 <= len) {
            if (rd16(chunk + 8) != 1) return false;   /* PCM only */
            info->channels = rd16(chunk + 10);
            info->sample_rate = rd32(chunk + 12);
            info->bits = rd16(chunk + 22);
            have_fmt = true;
        } else if (memcmp(chunk, "data", 4) == 0) {
            info->data_offset = (uint32_t)(pos + 8);
            info->data_bytes = size;
            return have_fmt;
        }
        pos += 8 + size + (size & 1);
    }
    return false;
}

bool wav_is_playable(const wav_info_t *info)
{
    return info->sample_rate == 44100 && info->bits == 16 && info->channels == 2;
}
