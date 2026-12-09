/* HOLD: the encoder key held down goes back.
 *
 * The gesture is a duration, not an event. LVGL 9.2 does report LV_EVENT_LONG_PRESSED for an encoder indev
 * (components/lvgl/src/indev/lv_indev.c:951), but it sends it to the indev's own callbacks and only reaches the
 * focused object when that object is neither editable nor scrollable - on a scrollable page it toggles the group's
 * edit mode instead and the object sees nothing (lv_indev.c:960-972). An object-level handler would therefore be
 * dead on exactly the pages a reader is most likely to be on, so the hold is timed here from the raw pressed state
 * the reader already reports.
 *
 * The state machine is a pure function of (pressed, now) so a suite can hold every press it can describe without a
 * panel, an indev or a device - the same reason hb_reader_map is pure.
 */
#ifndef HB_HOLD_H
#define HB_HOLD_H

#include <stdbool.h>
#include <stdint.h>

/* 800 ms, not the indev's own 600: LVGL reports its long press at 600 ms to whichever widget holds focus, and a back
 * gesture firing on the same tick would race it on the same press, decided by delivery order rather than by a
 * decision. The 200 ms keeps back strictly later, so a widget that uses that event keeps it. Nothing reads that
 * event today, which is why the gap costs nothing now and is worth having before something does. */
#define HB_HOLD_MS 800u

typedef struct {
    uint32_t down_ms;   /* when this press started */
    bool pressed;
    bool fired;         /* the gesture already fired for this press; one press, one back */
} hb_hold_t;

void hb_hold_init(hb_hold_t *h);
/* One tick. Returns 1 on the tick the hold completes, 0 otherwise - once per press, never twice. */
int hb_hold_step(hb_hold_t *h, bool pressed, uint32_t now_ms);
/* How long the current press has been down, 0 when nothing is pressed. Drives the progress arc. */
uint32_t hb_hold_held(const hb_hold_t *h, uint32_t now_ms);

#endif
