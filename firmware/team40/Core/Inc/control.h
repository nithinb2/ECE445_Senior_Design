#ifndef CONTROL_H
#define CONTROL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "buttons.h"
#include "ui.h"

typedef struct {
    uint32_t    now_ms;
    float       cad_spm;        /* from the IMU cadence detector */
    bool        cad_valid;
    const char *cad_status;
    int         bat_mv, bat_pct;
} control_in_t;

/* Device behaviour shared by the board and the host simulation: buttons, UART commands,
   cadence routing (IMU or simulated) and the periodic UART log. */
void control_init(void);
/* Follow mode only, music starts by itself, PLAY unused. manual_cadence: LEFT/RIGHT set the cadence
   (starts at 150 spm, steps of 10) in place of the IMU. */
void control_follow_only(bool manual_cadence);
/* FW_MODE 4: follow-only with the cadence from a recording. PLAY pauses/resumes (music and recording),
   holding PLAY swaps to manual cadence at the current value (LEFT/RIGHT step to the next multiple of 10)
   and back to the recording from its start. */
void control_replay_mode(void);
bool control_manual(void);
bool control_paused(void);
void control_update(const control_in_t *in);
void control_button(const btn_event_t *ev);
void control_command(const char *line);
void control_ui(ui_state_t *u);
void control_status_line(char *buf, size_t n);
bool control_sim_cadence(float *spm);

/* Provided by the board (app.c) or the host simulation. */
void control_print_imu(void);
void control_replay_pause(bool pause);   /* freeze/continue the recording where it is */
void control_replay_restart(void);       /* recording from the start, cadence detector reset */

#endif
