#pragma once
#include "lvgl.h"
#include "hb_app.h"
#include "hb_theme.h"
#include "hb_widgets.h"

void hb_apps_register_all(void);

lv_obj_t *hb_app_panel(lv_obj_t *parent, const char *title, int h);
int hb_app_region_h(void);
/* Q262: what did not fit on the page being built - a row the body could not hold, a bar wider than its
 * row, a label cut in its cell, a row whose source could not be recorded - as one note, or "" when the page
 * is as designed. The status strip draws it (hb_status_bar_note), because that is the one surface every page
 * carries. The note is reset at the
 * start of every page, so a page never shows a condition from the page before it. */
int hb_app_bar_overflow(void);
int hb_app_short_px(void);
/* Item 8: the panel's capacity in rows and the rows the body drew, -1 when the frame built no body. */
int hb_app_rows_max(void);
int hb_app_rows_drawn(void);
int hb_app_rows_total(void);
bool hb_app_rows_paragraph(void);
/* Q306: a page's rows are one shape, and the shape is decided per row today: row_would_stack() measures a row's two
 * labels and stacks them when they would not sit side by side, so a long pair wraps rather than clipping. The
 * page-level override the rows ask first (s_rows_stacked in hb_apps_ui.c) is reset to "each row decides" on every page
 * and nothing in the tree sets it, so a page cannot ask for one shape yet - which is what Q306 was about. Said here
 * rather than implied: the comment this replaces named hb_app_rows_fit(), a function that has never existed. */
int hb_app_label_overflow(void);
void hb_app_bar_check(lv_obj_t *bar);
int hb_app_body_compact(void);
void hb_app_fit_reset(void);
const char *hb_app_fit_note(void);
/* Q286 closed: how far the body scrolls on this page, for the frame record and the sweep. Never drawn. */
int hb_app_scroll_px(void);
/* Q397: how much of the page is below the fold, as measured. The offset the page is drawn at is
 * hb_app_scroll_px(). */
/* Q611: measure a page that is not an app body against the box that clips it, and record the same two fields the app
 * body's fit writes. It resizes nothing; it only says how much is below the fold and which box cut it. */
void hb_app_measure_overflow(lv_obj_t *container);
int hb_app_hidden_px(void);
/* Q599: which surface produced that count - "panel", "body" or "body-scroll". */
const char *hb_app_hidden_surface(void);

/* Q613 closed: the page turn, one level above the body's handoff. A page registers what "next page" means for it; a page that
 * registers nothing does not turn, and a handler that returns false is a page refusing in the open. */
/* Q705: the ring leaves the focused object for the page's first action - the same handoff Q704 gave the keypad, asked
 * from the input layer on a rotary board's press edge, where LVGL's encoder path sends no event at all for a scrollable
 * focus (lv_indev.c:908-917). Returns true when the ring moved. */
bool hb_app_forward_press(void);
void hb_app_set_page_turn(bool (*fn)(int dir));
bool hb_app_page_turn(int dir);
#ifdef HB_HOST_BUILD
typedef struct lv_obj_t lv_obj_t;
/* Q397: the body the last page was fitted into, for the frame harness. A frame of an app page is a
 * frame of this object, so the harness has to be able to name it rather than search for it. */
lv_obj_t *hb_app_body_last(void);
/* Q397: settle a scrolled body onto a line boundary, the same call the scroll-end event makes. */
void hb_app_body_snap(lv_obj_t *body);
#endif
/* Q303 closed: the one wording for "this list is longer than the page". The string form is for surfaces that draw text
 * rather than rows (the terminal), the row form for bodies; both say nothing when nothing was left out. */
const char *hb_app_list_more_str(char *buf, size_t n, const char *subject, int shown, int total);
void hb_app_list_more(lv_obj_t *body, const char *subject, int shown, int total);
void hb_app_body_fit(lv_obj_t *body);
lv_obj_t *hb_app_bar(lv_obj_t *parent);
/* Item 10: the bar's cells in their order, which is what "Back is the last cell" is a claim about. */
int hb_app_bar_cell_count(void);
const char *hb_app_bar_cell(int i);
int hb_app_row_h(void);
/* Q614: the page's body takes the focus once the page is built, so a press scrolls it rather than moving the focus. */
void hb_app_body_claim_focus(void);
int hb_app_body_bottom(void);
void hb_app_body_bottom_reset(void);
int hb_app_panel_chrome(void);
int hb_app_body_for(int bar_h);
/* Q13: a band above the body, reserved before the body is sized and drawn between the panel's title and the body.
 * The verdict on a page must never be the part that scrolls, and on a panel that holds two rows there is no room
 * for it inside the body: the page reserves it, the body rounds to whole rows in what is left, and the rows below
 * scroll to the ones the panel cannot hold. */
void hb_app_band_reserve(int h);
int hb_app_band_h_for(const char *text);
int hb_app_band_reserved(void);
lv_obj_t *hb_app_band(lv_obj_t *panel, const char *text, uint32_t col);
lv_obj_t *hb_app_body_h(lv_obj_t *panel, int h);
lv_obj_t *hb_app_row(lv_obj_t *parent, const char *left, const char *right, uint32_t color);
/* The text this row's label was built with, or NULL. The frame checker compares it
 * with what the toolkit drew: a row label is the one string that may not be cut. */
const char *hb_app_row_label_src(const lv_obj_t *o);
lv_obj_t *hb_app_note(lv_obj_t *parent, const char *text, uint32_t color);
/* The same note in a chosen face; it measures its height from that face. */
lv_obj_t *hb_app_note_face(lv_obj_t *parent, const char *text, uint32_t color, const lv_font_t *face);
