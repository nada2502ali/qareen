/* The two LVGL indevs the reader feeds (Q460 closed): a keypad for a board with keys, an encoder for a wheel or a
 * trackball, both on a board that has both. Compiled into the host build as well, so a frame can show a character
 * that arrived through the same reader a device uses. */
#ifndef HB_INPUT_INDEV_H
#define HB_INPUT_INDEV_H

#include "lvgl.h"
#include "hb_board_profile.h"

void hb_input_indev_init(void);
/* The same, for a caller that is drawing a board other than the one this binary was built for. */
void hb_input_indev_init_for(const hb_board_profile_t *p);
void hb_input_indev_attach_group(lv_group_t *g);
const char *hb_input_indev_kind(void);

/* HOLD: what the gesture is doing right now, for the console and the suites. */
typedef struct {
    bool pressed;
    bool fired;         /* the gesture completed for the press that is or was down */
    uint32_t held_ms;   /* how long the current press has been down */
    uint32_t threshold_ms;
} hb_input_hold_t;
void hb_input_hold_probe(hb_input_hold_t *out);

#endif
