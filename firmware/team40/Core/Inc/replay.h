#ifndef REPLAY_H
#define REPLAY_H

#include <stdbool.h>
#include <stdint.h>

#include "cadence.h"

/* Plays recorded accelerometer data from the SD card into the cadence detector in place of the IMU.
   IMU.BIN: little-endian int16 x, y, z per sample at 200 Hz, 2048 LSB/g (the ICM-42688 setting the
   firmware uses). Made by demo/cadence_demo --bin. Loops at the end of the file. */
#define REPLAY_FILE "IMU.BIN"
#define REPLAY_HZ   200u

bool     replay_open(uint32_t now_ms);                  /* false if the file is missing or empty */
void     replay_close(void);
void     replay_poll(cadence_t *c, uint32_t now_ms);    /* pushes the samples due by now_ms */
void     replay_pause(uint32_t now_ms);                 /* hold the position */
void     replay_resume(uint32_t now_ms);                /* continue from the held position */
bool     replay_restart(uint32_t now_ms);               /* back to the start of the file */
bool     replay_paused(void);
bool     replay_ok(void);
uint32_t replay_last_ms(void);                          /* time of the newest pushed sample */
float    replay_pos_s(void);                            /* position in the recording */
float    replay_len_s(void);

#endif
