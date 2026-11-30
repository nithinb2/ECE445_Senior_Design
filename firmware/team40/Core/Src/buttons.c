#include "buttons.h"

#include <string.h>

#define LONG_N    (BTN_LONG_MS / BTN_SAMPLE_MS)
#define REPEAT_N  (BTN_REPEAT_MS / BTN_SAMPLE_MS)
#define RATE_N    (BTN_RATE_MS / BTN_SAMPLE_MS)

void buttons_init(buttons_t *b)
{
    memset(b, 0, sizeof(*b));
}

static void emit(buttons_t *b, int btn, btn_ev_type_t type)
{
    uint8_t next = (uint8_t)((b->head + 1) % 16);
    if (next == b->tail) return;               /* full: drop */
    b->q[b->head].btn = (uint8_t)btn;
    b->q[b->head].type = (uint8_t)type;
    b->head = next;
}

void buttons_sample(buttons_t *b, uint8_t raw)
{
    for (int i = 0; i < BTN_COUNT; i++) {
        uint8_t m = (uint8_t)(1u << i);
        bool now = raw & m, was = b->stable & m;

        if (now == was) {
            b->count[i] = 0;
        } else if (++b->count[i] >= BTN_DEBOUNCE) {
            b->count[i] = 0;
            b->stable ^= m;
            b->held[i] = 0;
            if (now) {
                if (i == BTN_PLAY) b->long_sent = false;
                else emit(b, i, EV_PRESS);
            } else if (i == BTN_PLAY && !b->long_sent) {
                emit(b, i, EV_PRESS);
            }
            continue;
        }

        if (!(b->stable & m)) continue;
        if (b->held[i] < 0xFFFF) b->held[i]++;
        if (i == BTN_PLAY) {
            if (!b->long_sent && b->held[i] >= LONG_N) {
                b->long_sent = true;
                emit(b, i, EV_LONG);
            }
        } else if (b->held[i] >= REPEAT_N && (b->held[i] - REPEAT_N) % RATE_N == 0) {
            emit(b, i, EV_REPEAT);
        }
    }
}

bool buttons_get(buttons_t *b, btn_event_t *ev)
{
    if (b->tail == b->head) return false;
    *ev = b->q[b->tail];
    b->tail = (uint8_t)((b->tail + 1) % 16);
    return true;
}

const char *button_name(int btn)
{
    static const char *names[] = { "PLAY", "UP", "DOWN", "LEFT", "RIGHT" };
    return btn >= 0 && btn < BTN_COUNT ? names[btn] : "?";
}

#ifdef USE_HAL_DRIVER
#include "main.h"

static buttons_t board;
static volatile bool running;

uint8_t buttons_raw(void)
{
    uint32_t idr = ~GPIOC->IDR;     /* pressed reads low */
    return (uint8_t)(((idr & BTN_PLAY_Pin) ? 1u << BTN_PLAY : 0) | ((idr & BTN_UP_Pin) ? 1u << BTN_UP : 0) |
                     ((idr & BTN_DOWN_Pin) ? 1u << BTN_DOWN : 0) | ((idr & BTN_LEFT_Pin) ? 1u << BTN_LEFT : 0) |
                     ((idr & BTN_RIGHT_Pin) ? 1u << BTN_RIGHT : 0));
}

void buttons_start(void)
{
    buttons_init(&board);
    board.stable = buttons_raw();     /* a button held at boot doesn't fire */
    board.long_sent = true;
    running = true;
}

bool buttons_event(btn_event_t *ev)
{
    return buttons_get(&board, ev);
}

/* Replaces the weak HAL tick: same 1 ms count, plus button sampling every 5 ms. */
void HAL_IncTick(void)
{
    static uint8_t div;
    uwTick += uwTickFreq;
    if (running && ++div >= BTN_SAMPLE_MS) {
        div = 0;
        buttons_sample(&board, buttons_raw());
    }
}
#endif
