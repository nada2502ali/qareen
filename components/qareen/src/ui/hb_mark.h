#pragma once
#include <stdint.h>

/* The mark's frame, and the one rule that reads it.
 *
 * The mark is drawn in two passes: the form in ink, the accent in its own pass on top. A clean frame draws both.
 * An alert frame draws the accent in paper, because on an alert the accent has stopped being a signal and the
 * frame's own alert fill is carrying the message.
 *
 * That rule lived at each call site as a colour name, which is how the boot picture and the mark could draw the
 * same frame two ways. It is a pure function of two colours, so it is here rather than in the drawing code: a
 * suite can hold it to every frame with no display, and the drawing code passes the pair it is drawing with.
 */
typedef enum { HB_MARK_CLEAN, HB_MARK_ON_ALERT } hb_mark_frame_t;

/* The accent to draw on `frame`, given the pair the surface is drawing with. */
static inline uint32_t hb_mark_edge_of(uint32_t paper, uint32_t accent, hb_mark_frame_t frame)
{
    return frame == HB_MARK_ON_ALERT ? paper : accent;
}
