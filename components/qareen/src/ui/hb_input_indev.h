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
/* Q722: can a character reach a page on this device? Not "does the board have a keyboard": the same board gains a text
 * source the moment a serial, USB or BLE keyboard backend is present, so a page that asked the board would keep drawing a
 * field nothing can fill. The question is the input layer's and it is asked every time a page is built. */
bool hb_input_can_type(void);
/* End the press in flight: the toolkit's pressed object is cleared, and the device is told to wait for a real release
 * before it acts again - which is what stops a RELEASED/CLICKED pair reaching an object that never saw a press (Q724).
 * Not host-only: the ui calls it on every build. */
void hb_input_indev_cancel_press(void);
#ifdef HB_HOST_BUILD
/* Rule 27: inputs the reader took, against the inputs the harness asked for. A short count is a silence, and a
 * silence must never be reported as "the press did nothing". */
int hb_input_indev_delivered(void);
void hb_input_indev_delivered_reset(void);
#endif

#endif
