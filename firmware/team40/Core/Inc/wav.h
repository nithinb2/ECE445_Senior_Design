#ifndef WAV_H
#define WAV_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define WAV_HEADER_READ 512

typedef struct {
    uint32_t sample_rate;
    uint16_t channels;
    uint16_t bits;
    uint32_t data_offset;
    uint32_t data_bytes;
} wav_info_t;

/* Parses a RIFF/WAVE header from the first bytes of a file. */
bool wav_parse_header(const uint8_t *buf, size_t len, wav_info_t *info);

/* True for the format the player supports: 44.1 kHz, 16-bit, stereo PCM. */
bool wav_is_playable(const wav_info_t *info);

#endif
