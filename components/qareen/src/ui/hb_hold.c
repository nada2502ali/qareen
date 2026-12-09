#include "hb_hold.h"

void hb_hold_init(hb_hold_t *h)
{
    if (!h) return;
    h->down_ms = 0;
    h->pressed = false;
    h->fired = false;
}

int hb_hold_step(hb_hold_t *h, bool pressed, uint32_t now_ms, bool owned_elsewhere)
{
    if (!h) return 0;
    if (owned_elsewhere) {
        /* Someone else owns this press: it is not a gesture, it does not start a clock and it cannot complete. */
        h->pressed = false;
        h->fired = false;
        return 0;
    }
    if (pressed && !h->pressed) {
        /* The rising edge only starts the clock. A press of any length reaches here, so a threshold of zero
         * completes on the tick after the press rather than on the press itself - which is what makes a
         * short-press test go red when the threshold is planted at zero instead of passing by accident. */
        h->pressed = true;
        h->down_ms = now_ms;
        h->fired = false;
        return 0;
    }
    if (!pressed) {
        h->pressed = false;
        h->fired = false;
        return 0;
    }
    if (h->fired) return 0;
    /* Unsigned difference, so a tick counter that wraps does not turn a hold into an instant. */
    if ((uint32_t)(now_ms - h->down_ms) >= HB_HOLD_MS) {
        h->fired = true;
        return 1;
    }
    return 0;
}

uint32_t hb_hold_held(const hb_hold_t *h, uint32_t now_ms)
{
    if (!h || !h->pressed) return 0;
    return (uint32_t)(now_ms - h->down_ms);
}
