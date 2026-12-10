#pragma once
#include "lvgl.h"
#include "hb_toolkit.h"

/* The application box.
 *
 * Every application screen is the same object: one hairline frame, an identity
 * strip that says which application this is and what it is allowed to touch, an
 * optional content region the application fills, one options surface with the
 * same row anatomy in every app, and a footer that carries the app's own last
 * word. Before this, each app hand-rolled panels at fixed pixel heights (148,
 * 132, 44) and the same screen looked like three different products; on a
 * 135 px board those heights ran off the bottom and the page looked finished
 * while it had silently dropped a fact.
 *
 * The box lays itself out with flex growth and no pixel arithmetic, so the same
 * code fills 320x240, 240x135 and 800x480 without a per-board branch. What does
 * not fit in the options surface scrolls, and the surface says how many options
 * there are and which one is in view, rather than quietly cutting the list. */

typedef enum {
    HB_OPT_ACTION = 0,  /* runs when the row is activated; value is the verb */
    HB_OPT_CHOICE,      /* value is the current choice; activating cycles it */
    HB_OPT_TOGGLE,      /* value is on/off; activating flips it */
    HB_OPT_READOUT,     /* a value with no control: measured, not settable */
    HB_OPT_LOCKED,      /* cannot be changed here; the row says so and why */
} hb_opt_kind_t;

typedef struct {
    const char *key;      /* left cell: "Pin", "Sort", "Scan" */
    const char *value;    /* right cell: "GPIO 5", "RSSI", "run" */
    hb_opt_kind_t kind;
    lv_event_cb_t cb;     /* ACTION/CHOICE/TOGGLE: called on activation */
    void *user;
} hb_opt_t;

/* Build the box inside `parent` (the app workspace) and return it. `scope` is
 * the one-word statement of what this app may touch ("RX ONLY", "LOCAL"), drawn
 * in the identity strip; pass NULL when the app has nothing to declare. */
lv_obj_t *hb_appbox_begin(lv_obj_t *parent, const char *scope, const char *icon_key);

/* What the box is doing right now: IDLE, SCANNING, SELECTED, REFUSED. Drawn at
 * the right end of the identity strip, so the frame carries the app's state
 * instead of repeating the name the page header already shows. */
void hb_appbox_set_state(lv_obj_t *box, const char *text, uint32_t color);

/* The height this box was given on this panel, in pixels. An app that chooses
 * what to show by available room asks this instead of guessing. */
int hb_appbox_height(lv_obj_t *box);

/* The content region. Optional: an app with nothing to show gets a box made of
 * its options alone, and the options take the whole space. */
lv_obj_t *hb_appbox_body(lv_obj_t *box);

/* Show or hide the content region after it is built. An app with more content
 * than the box can hold at once (a list, a chart) puts it behind an action row
 * and swaps to it, rather than leaving the options with two rows of ten. */
void hb_appbox_body_show(lv_obj_t *box, bool show);

/* Build the options surface. Called once per screen build, and again when an app
 * swaps the surface (the previous rows are cleared first). */
void hb_appbox_options(lv_obj_t *box, const hb_opt_t *opts, uint8_t n);

/* The app's own last word: a scan result, a refusal, a readback. */
void hb_appbox_footer(lv_obj_t *box, const char *text, uint32_t color);
/* Give every row list in the box's body (a child marked LV_OBJ_FLAG_USER_4) whole rows of the body's
 * content box. The box calls it after its own layout; an app calls it after it changes the body's
 * contents, so a list never draws its last row sliced by a panel edge. */
void hb_appbox_fit_rows(lv_obj_t *box);

/* The same, with a short form for panels that cannot hold the long one. The box
 * measures and picks: a sentence cut to "nothing is tran..." is worse than a
 * shorter sentence that ends, especially when the sentence is a safety claim. */
void hb_appbox_footer2(lv_obj_t *box, const char *wide, const char *narrow, uint32_t color);

/* Live updates, by option key, so an app never keeps a pointer into the box. */
void hb_appbox_set_value(lv_obj_t *box, const char *key, const char *value);

/* Read back what the box is drawing. The app-layer harness asserts the screen, not
 * the variable behind it: a refused drive that still printed "Level 1" beside a
 * REFUSED chip (Q80) is invisible to any test that reads the state variable. All
 * four return "" rather than NULL so a caller can print them. */
const char *hb_appbox_get_value(lv_obj_t *box, const char *key);
const char *hb_appbox_get_state(lv_obj_t *box);
const char *hb_appbox_get_footer(lv_obj_t *box);
/* The word in the scope slot (Q629, closed): what the box may touch, never what it is doing. */
const char *hb_appbox_get_scope(lv_obj_t *box);
/* The box the last app built, and its n-th option row, so a harness can press one. */
lv_obj_t *hb_appbox_current(void);
lv_obj_t *hb_appbox_option(lv_obj_t *box, uint8_t i);
void hb_appbox_set_footer(lv_obj_t *box, const char *text, uint32_t color);
