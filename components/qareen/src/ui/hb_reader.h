/* The reader: what the control surface said, in the vocabulary the widgets understand (Q460 closed).
 *
 * The HAL fills key, ch and shift for a board with keys and ticks and pressed for a board with a wheel or a
 * trackball. The reader used to copy ticks and pressed and drop everything else, so on the cardputer every
 * keystroke arrived as a press on the focused widget, focus never moved, and no character reached any field.
 *
 * The mapping is a pure function of one polled state, deliberately: a suite can hold every key the HAL can
 * report to the key the widget would receive without a panel, an indev or a device, which is what makes the
 * two populations of boards - keys and rotation - testable in one place.
 */
#ifndef HB_READER_H
#define HB_READER_H

#include <stdbool.h>
#include <stdint.h>
#include "hb_hal.h"

typedef enum {
    HB_RK_NONE = 0,
    HB_RK_NEXT,     /* move focus forward */
    HB_RK_PREV,     /* move focus back */
    HB_RK_ENTER,    /* activate the focused widget */
    HB_RK_BACK,     /* leave, or delete one character in a field */
    HB_RK_CHAR,     /* a printable character, in ch */
    HB_RK_LEFT,     /* the left arrow: a key a page can receive, not a focus move */
    HB_RK_RIGHT,    /* the right arrow */
} hb_reader_key_t;

typedef struct {
    hb_reader_key_t key;
    char ch;        /* valid when key == HB_RK_CHAR */
    int8_t ticks;   /* detents since the last poll, for a wheel or a trackball */
    bool pressed;   /* the switch is down now */
    bool released;  /* it came up since the last poll */
} hb_reader_out_t;

/* One poll in, one event out. Shift is applied here rather than by the keyboard driver, because the HAL
 * reports it as a state and the character it belongs to is decided at the moment the key goes down. */
void hb_reader_map(const hb_input_state_t *st, hb_reader_out_t *out);

#endif
