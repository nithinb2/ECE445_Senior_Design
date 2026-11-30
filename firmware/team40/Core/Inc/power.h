#ifndef POWER_H
#define POWER_H

#include <stdbool.h>
#include <stdint.h>

#define VBAT_SHUTDOWN_MV   3300
#define VBAT_ABSENT_MV     2500     /* below this nothing is on VSYS (bench supply on 3.3 V), never shut down */
#define VBAT_LOW_COUNT     12       /* consecutive 250 ms readings under the limit (3 s) */
#define VBAT_LOW_PCT       10

typedef struct {
    float mv;                       /* smoothed VSYS */
    int   pct;
    uint8_t below;
    bool  shutdown;                 /* set once; the app powers down */
} power_t;

int  battery_percent(int mv);       /* single LiPo cell, 3.30 V = 0 % */
void power_init(power_t *p, int mv);
void power_update(power_t *p, int mv);

int  power_read_mv(void);           /* VSYS through the R305/R306 divider on PA0 */

#endif
