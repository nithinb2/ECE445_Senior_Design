#ifndef BUTTONS_H
#define BUTTONS_H

#include <stdbool.h>
#include <stdint.h>

#define BTN_SAMPLE_MS    5
#define BTN_DEBOUNCE     4        /* identical samples to accept a change (20 ms) */
#define BTN_LONG_MS      2000     /* PLAY held this long switches mode */
#define BTN_REPEAT_MS    500      /* held arrows repeat after this ... */
#define BTN_RATE_MS      150      /* ... every this often */

typedef enum { BTN_PLAY, BTN_UP, BTN_DOWN, BTN_LEFT, BTN_RIGHT, BTN_COUNT } btn_t;

typedef enum {
    EV_PRESS,       /* arrows: on press. PLAY: on release if it was not held */
    EV_REPEAT,      /* arrows held down */
    EV_LONG,        /* PLAY held for BTN_LONG_MS */
} btn_ev_type_t;

typedef struct {
    uint8_t btn;
    uint8_t type;
} btn_event_t;

typedef struct {
    uint8_t  stable;            /* bit set = pressed */
    uint8_t  count[BTN_COUNT];
    uint16_t held[BTN_COUNT];   /* samples held */
    bool     long_sent;
    btn_event_t q[16];
    volatile uint8_t head, tail;
} buttons_t;

void buttons_init(buttons_t *b);
/* One 5 ms sample; bit i set = button i pressed. Runs in the SysTick interrupt on the board. */
void buttons_sample(buttons_t *b, uint8_t pressed);
bool buttons_get(buttons_t *b, btn_event_t *ev);
const char *button_name(int btn);

/* Board: SysTick sampling of PC0/1/2/4/5 (active low). */
void buttons_start(void);
bool buttons_event(btn_event_t *ev);
uint8_t buttons_raw(void);

#endif
