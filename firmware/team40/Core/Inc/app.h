#ifndef APP_H
#define APP_H

/* What runs:
   0 = player, Follow mode, cadence from the IMU
   1 = bring-up checks (bringup.c)
   2 = player, Follow mode, cadence set with LEFT/RIGHT (demo without the IMU)
   3 = full player: PLAY play/pause, hold PLAY for Target mode, cadence from the IMU
   4 = player, Follow mode, cadence from a recording (IMU.BIN on the SD card) instead of the IMU */
#ifndef FW_MODE
#define FW_MODE 4
#endif

void app_init(void);
void app_task(void);

#endif
