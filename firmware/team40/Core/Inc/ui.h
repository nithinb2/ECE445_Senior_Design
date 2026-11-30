#ifndef UI_H
#define UI_H

#include <stdbool.h>
#include "gfx.h"

typedef struct {
    bool        target_mode;
    int         target;
    bool        cad_valid;
    float       cad;
    const char *cad_status;     /* shown when not valid */
    bool        cad_sim;        /* cadence comes from the UART "cad" command */
    float       tempo;          /* playback BPM, 0 when stopped */
    float       ratio;
    const char *title;
    int         play;           /* 0 stopped, 1 playing, 2 paused */
    int         volume;         /* 0-15 */
    int         battery;        /* percent, < 0 unknown */
    float       muffle;         /* 0-1 */
    float       pos_s, dur_s;
    const char *error;
    const char *banner;
} ui_state_t;

void ui_render(gfx_t *g, const ui_state_t *u);

#endif
