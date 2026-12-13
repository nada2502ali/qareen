#pragma once
#include "lvgl.h"
#include "hb_icons_px.h"
#include "hb_mark.h"

typedef enum {
    HB_ICON_NONE = 0, HB_ICON_WIFI, HB_ICON_BLE, HB_ICON_RF, HB_ICON_NFC, HB_ICON_IR,
    HB_ICON_GPIO, HB_ICON_SENSORS, HB_ICON_FILES, HB_ICON_SETTINGS, HB_ICON_MONITOR,
    HB_ICON_DEFENSE, HB_ICON_MISSION, HB_ICON_TERMINAL, HB_ICON_HOME, HB_ICON_LOGS,
    HB_ICON_SHIELD, HB_ICON_BATTERY, HB_ICON_CLOCK, HB_ICON_CHIP, HB_ICON_BACK,
} hb_icon_t;

hb_icon_t hb_icon_from_key(const char *key);
lv_obj_t *hb_icon(lv_obj_t *parent, hb_icon_t icon, int size, uint32_t color);
/* A glyph from the approved sheet's icon set at the size the sheet draws it, in the colour asked
 * for. NULL when the sheet has no glyph under that registry key: the caller draws nothing rather
 * than a substitute. The masks are generated (tools/gen_sheet_icons.py) from the sheet's own path
 * data, so this is the sheet's drawing and not a lookalike from another icon set. */
lv_obj_t *hb_sheet_glyph(lv_obj_t *parent, const char *key, uint32_t color);
/* The narrow blitter: one uint32_t per row, so it stops at 32 px, at 1x or 2x and never a fractional scale.
 * Icons, the mark and the toolkit tiles all go through it. The wide rows - a picture 210 px across - go through
 * hb_px_blit_bytes below, which takes bytes per row instead of words; the two are the same run-length loop at
 * two row widths, and neither replaces the other. */
void hb_px_blit(lv_layer_t *layer, const lv_area_t *box, const uint32_t *rows,
                uint8_t w, uint8_t h, uint8_t scale, uint32_t color);

/* The wide-row form: (w + 7) / 8 bytes per row, most significant bit first, no scaling. hb_px_blit above
 * takes one uint32_t per row and stops at 32 px, which is why a 210 px picture could exist as a header and
 * could not be drawn. */
void hb_px_blit_bytes(lv_layer_t *layer, const lv_area_t *box, const uint8_t *rows,
                      int w, int h, uint32_t color);
/* Nearest grid for a key: the 16 grid when one exists, else the 24 grid. Used only by hb_icon()
 * in hb_widgets.c now that the launcher draws the sheet's own glyphs instead of the pixel set. */
/* The accent to draw on this frame, from the active board's palette (hb_pal_signal when the board names none):
 * the accent on a clean frame, paper on an alert one. The mark and the boot picture both ask here, so they
 * cannot disagree about what an alert frame looks like. hb_mark_frame_t is in hb_mark.h. */
uint32_t hb_mark_edge(hb_mark_frame_t frame);
lv_obj_t *hb_logo(lv_obj_t *parent, int size, uint32_t fill, uint32_t edge);
void hb_ctx_free_cb(lv_event_t *e);
lv_obj_t *hb_status_bar(lv_obj_t *parent);
void hb_status_bar_refresh(lv_obj_t *bar);
/* Q712: the strip's left word in place of the scope's, or NULL for the scope's own. */
void hb_status_bar_word(const char *word);
/* Pixels the status bar's right cluster starts inside its left one; 0 when the two clear each other. */
int hb_strip_overlap(void);
/* Harness hooks for the shed order: re-run the fit at the width the harness asks for, and ask whether an
 * item came out drawn. The order is a policy - which glyph the bar gives up first - and no board's bar is
 * narrow enough to reach its last steps, so without these the order is a line nobody tests. */
/* a closed finding: the owner mark's state after the last fit pass: 1 hidden, 0 visible, -1 no owner item on the bar. */
void hb_strip_owner_state(int *hidden, int *compacted);

void hb_strip_refit(void);
void hb_status_bar_note(const char *text);
/* Q290: the form the strip actually drew - the full wording, or its first word when the bar had to choose between
 * the note's detail and the clock. The record carries both so the glass can be held to what it drew. */
const char *hb_status_bar_note_drawn(void);
/* Q286 closed: whether this frame is a fixture frame that carries the tag, and whether the tag is on the glass in it.
 * The record keeps both, because the note displaces the tag on a 170 px panel and a picture must not be the only
 * place the fact lives. */
bool hb_status_bar_tag_bound(void);
bool hb_status_bar_tag_shown(void);   /* Q286 closed: what did not fit, or "" to clear */
bool hb_strip_item_visible(const char *tag);
/* Q282 closed: how many shed steps found no item to shed. A bar that is missing an item is a bar built wrong, and this
 * is the number a frame check refuses on. */
unsigned hb_strip_missing_steps(void);
#include "hb_strip_fit.h"
lv_obj_t *hb_card(lv_obj_t *parent, int w, int h, bool selected);
lv_obj_t *hb_chip(lv_obj_t *parent, const char *text, uint32_t color);
void hb_chip_set_text(lv_obj_t *chip, const char *text);
lv_obj_t *hb_label(lv_obj_t *parent, const char *text, uint32_t color, const lv_font_t *font);

/* The same label, but set through the formatted path, which is the only one LVGL shapes: lv_label_set_text stores the
 * bytes as they came and an Arabic string then draws as isolated letters. Use this for any string that may be Arabic;
 * for a Latin string the two are identical. */
lv_obj_t *hb_label_shaped(lv_obj_t *parent, const char *text, uint32_t color, const lv_font_t *font);
/* The string as it will be drawn: shortened by measurement, with a visible mark.
 * A line the box cuts is a screen that looks complete and is not. */
void hb_fit_line(char *out, size_t cap, const char *in, int32_t max_w, const lv_font_t *font);
/* Whether the face actually carries a glyph for this codepoint. A face that does
 * not carries none: LVGL then draws its fallback box, which reads as a broken
 * character rather than as a missing one. */
bool hb_font_has(const lv_font_t *font, uint32_t cp);
/* The codepoints in `t` that the face has no glyph for, or 0 if none are missing. */
uint32_t hb_text_first_missing(const lv_font_t *font, const char *t);
lv_obj_t *hb_button(lv_obj_t *parent, const char *text, uint32_t color,
                    lv_event_cb_t cb, void *user);
/* A bar-sized button: one row tall, in the micro face, so four actions fit on one line at 170 px. The
 * bar must never wrap - wrapped it measured 173 px on the 170x320 boards and left the record one row -
 * and it must never hang off the edge, so the label size is what gives way, not the line. */
lv_obj_t *hb_button_sm(lv_obj_t *parent, const char *text, uint32_t color,
                       lv_event_cb_t cb, void *user);
/* The page's actions join the input group after its rows: the default order is body first, actions last. Called by
 * the page assembler once the body is built, so a page does not repeat the rule and build order cannot decide it. */
void hb_actions_join_group(lv_obj_t *bar);
/* Cleared when a page build begins, so a bar can only be joined by the build that made it. */
void hb_app_page_bar_forget(void);
/* Q702: how the deferred press path answered - sent, and dropped because the object was gone. Read by the driven record. */
void hb_button_click_counts(unsigned *sent, unsigned *dropped);
lv_obj_t *hb_kv_row(lv_obj_t *parent, const char *key, const char *value, uint32_t vcolor);
lv_obj_t *hb_gauge(lv_obj_t *parent, int w, const char *label, const char *value,
                   int pct, uint32_t color);
