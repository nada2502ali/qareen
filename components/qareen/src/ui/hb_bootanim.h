#pragma once
#include "lvgl.h"
#include "hb_bootpic_px.h"

/* The boot picture and its arrival.
 *
 * The picture is the owner's artwork at one bit per pixel, most significant bit
 * first, drawn by hb_px_blit_bytes() - byte rows of any width, the form the tree
 * already has and proves in host/tests/test_px_blit.c. The accent is a second
 * pass, so it can be a different colour on every frame and can be cut to paper on
 * an alert frame without a second code path.
 *
 * The beats are pure functions of the header's rows: a beat never redraws the
 * picture into a buffer, it moves the row pointer and, for the two beats that
 * change the shape of a row (the emerge dither and the slice), it packs the few
 * rows that change into a small static band. So the arrival costs no RAM worth
 * naming and the picture itself stays in flash.
 */
typedef struct {
    const uint8_t *shape;    /* MSB-first byte rows, row_bytes each */
    const uint8_t *accent;   /* a subset of shape, same layout */
    uint16_t w, h, row_bytes;
    int16_t x, y;            /* the box on its panel */
    uint16_t eye_ymid;       /* the row the eyes straddle: the eyes beat cuts there */
} hb_bootpic_t;

extern const hb_bootpic_t hb_bootpic_td;   /* 210x240 at (55,0) on a 320x240 panel */
extern const hb_bootpic_t hb_bootpic_cp;   /* 118x135 at (61,0) on a 240x135 panel */

/* Build the picture at its own position, dark (beat 0). The two colours are
 * draw-time arguments, never constants here: one bit, two colours, no colour
 * image. Returns NULL when the object cannot be created, so a caller can fall
 * back to what it drew before rather than leave the panel empty. */
lv_obj_t *hb_bootanim(lv_obj_t *parent, const hb_bootpic_t *pic, uint32_t ink, uint32_t accent);

/* Show one beat. Returns its duration in ms, or 0 when the beat is out of range -
 * a caller that walks the table can stop on the 0 instead of counting to a
 * constant that might change. */
uint16_t hb_bootanim_show(lv_obj_t *obj, int beat);
int hb_bootanim_beats(void);
/* The beat that holds the whole picture with the eyes in: the frame a still of the
 * boot should show, found in the table rather than written as an index, so a change
 * to the arrival does not leave a still of the wrong moment behind. */
int hb_bootanim_hold_beat(void);

/* Recolour without moving: the accent follows the frame, the way the mark's does.
 * An alert frame cuts the eyes to paper and leaves the body alone. */
void hb_bootanim_colours(lv_obj_t *obj, uint32_t ink, uint32_t accent);

/* Walk the table on LVGL's timer and call `done` after the last beat. A fault
 * never waits behind an animation: the caller can delete the object instead. */
void hb_bootanim_start(lv_obj_t *obj, void (*done)(void));

/* Stop the walk where it is. The beat on screen stays; only the timer goes. A still
 * frame of the boot needs this, and so does a caller that has something more urgent
 * to put on the panel than the rest of the arrival. */
void hb_bootanim_stop(lv_obj_t *obj);
