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
void control_update(const control_in_t *in);
void control_button(const btn_event_t *ev);
void control_command(const char *line);
void control_ui(ui_state_t *u);
void control_status_line(char *buf, size_t n);
bool control_sim_cadence(float *spm);

/* Provided by the board (app.c) or the host simulation. */
void control_print_imu(void);

#endif
