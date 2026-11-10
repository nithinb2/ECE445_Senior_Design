#ifndef BRINGUP_H
#define BRINGUP_H

/* Board bring-up: runs each hardware check once and prints PASS/FAIL on USART2 (115200 8N1). */
void bringup_run(void);

/* Main loop: plays the first track from INDEX.CSV.
 * UP/DOWN change the tempo ratio, PLAY pauses, RIGHT skips to the next track. */
void bringup_task(void);

#endif
