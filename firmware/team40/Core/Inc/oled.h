#ifndef OLED_H
#define OLED_H

#include <stdbool.h>
#include "gfx.h"

#define OLED_ADDR        0x3C
#define OLED_I2C_HZ      400000      /* drop to 100000 if the module's pull-ups can't keep up */
#define OLED_COL_OFFSET  0           /* 2 for SH1106-based modules */
#define OLED_CHUNK       32

bool oled_init(void);
bool oled_ok(void);
gfx_t *oled_fb(void);           /* draw here, then oled_commit() */
void oled_commit(void);         /* marks the frame for sending */
void oled_task(void);           /* sends at most one changed 32-byte chunk (~0.8 ms) per call */
bool oled_busy(void);
void oled_power(bool on);

#endif
