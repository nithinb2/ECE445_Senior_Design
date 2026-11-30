#ifndef APP_H
#define APP_H

/* 1 = bring-up checks (bringup.c), 0 = the full player. */
#ifndef FW_BRINGUP
#define FW_BRINGUP 1
#endif

void app_init(void);
void app_task(void);

#endif
