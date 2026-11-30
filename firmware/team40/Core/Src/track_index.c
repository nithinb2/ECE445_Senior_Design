#include "track_index.h"

#include <stdlib.h>
#include <string.h>

/* One CSV field; handles "quoted, fields" with "" for a quote. */
static const char *next_field(const char *p, const char *end, char *dst, size_t dst_len)
{
    size_t n = 0;
    bool quoted = p < end && *p == '"';
    if (quoted) p++;
    while (p < end) {
        char ch = *p;
        if (quoted && ch == '"') {
            if (p + 1 < end && p[1] == '"') {
                p++;
            } else {
                quoted = false;
                p++;
                continue;
            }
        } else if (!quoted && ch == ',') {
            break;
        }
        if (n + 1 < dst_len) dst[n++] = ch;
        p++;
    }
    dst[n] = '\0';
    return p < end ? p + 1 : p;
}

void track_index_clear(track_index_t *idx)
{
    idx->count = 0;
}

bool track_index_add_line(track_index_t *idx, const char *line, size_t len)
{
    const char *p = line, *end = line + len;
    if (end > p && end[-1] == '\r') end--;
    if (idx->count >= TRACK_MAX || end == p) return false;

    track_t *t = &idx->tracks[idx->count];
    float *vals[] = { &t->bpm, &t->confidence, &t->first_beat_s, &t->duration_s };
    char field[24];

    p = next_field(p, end, t->file, sizeof(t->file));
    if (t->file[0] == '\0') return false;
    for (int i = 0; i < 4; i++) {
        p = next_field(p, end, field, sizeof(field));
        char *stop;
        *vals[i] = strtof(field, &stop);
        if (stop == field) return false;   /* also rejects the header line */
    }
    if (t->bpm <= 0.0f) return false;
    next_field(p, end, t->title, sizeof(t->title));
    idx->count++;
    return true;
}

int track_index_parse(track_index_t *idx, const char *text, size_t len)
{
    const char *p = text, *end = text + len;
    track_index_clear(idx);
    while (p < end) {
        const char *eol = memchr(p, '\n', (size_t)(end - p));
        const char *line_end = eol ? eol : end;
        track_index_add_line(idx, p, (size_t)(line_end - p));
        p = eol ? eol + 1 : end;
    }
    return idx->count;
}
