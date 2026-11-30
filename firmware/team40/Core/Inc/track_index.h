#ifndef TRACK_INDEX_H
#define TRACK_INDEX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define TRACK_MAX         64
#define TRACK_NAME_LEN    13
#define TRACK_TITLE_LEN   24
#define TRACK_INDEX_FILE  "INDEX.CSV"

typedef struct {
    char  file[TRACK_NAME_LEN];
    float bpm;
    float confidence;
    float first_beat_s;
    float duration_s;
    char  title[TRACK_TITLE_LEN];   /* truncated, empty when the CSV has none */
} track_t;

typedef struct {
    track_t  tracks[TRACK_MAX];
    uint16_t count;
} track_index_t;

/* INDEX.CSV is written by tools/music_prep. The header and malformed lines are skipped. */
void track_index_clear(track_index_t *idx);
bool track_index_add_line(track_index_t *idx, const char *line, size_t len);
int  track_index_parse(track_index_t *idx, const char *text, size_t len);

#endif
