#pragma once
#include "lvgl.h"
#include "hb_boottrust.h"
#include "hb_claims.h"
void hb_screen_home_build(lv_obj_t *parent);
/* The first tile that can open, for the initial focus. NULL before the build. */
lv_obj_t *hb_screen_home_first(void);
/* Q574: the page arithmetic, for the checker that walks every page of every board. */
uint16_t hb_screen_home_pages(void);
uint16_t hb_screen_home_page(void);
uint16_t hb_screen_home_tiles(void);
uint16_t hb_screen_home_total(void);
uint16_t hb_screen_home_per_page(void);
/* Q884: the group the current launcher page shows. */
uint8_t hb_screen_home_page_cat(void);
const char *hb_screen_home_more_key(void);
bool hb_screen_home_card_box(int i, int kind, int *x1, int *y1, int *x2, int *y2);
int hb_screen_home_card_count(void);
/* The sheet's head and footer as the launcher draws them, for the app pages built the sheet's way. */
void hb_sheet_head(lv_obj_t *parent, int16_t w, int16_t y, const char *crumb, const char *title, const char *pos,
                    const lv_font_t *mf);
void hb_sheet_footer(lv_obj_t *parent, int16_t w, int16_t y, const char *const *acts, const uint32_t *cols, uint8_t n,
                     const lv_font_t *mf);
/* The same footer with its exit cell live and marked as the page's back control: the cell already names the gesture, and
 * on the narrow panel it is the only place both the gesture and the crumb fit. */
void hb_sheet_footer_back(lv_obj_t *parent, int16_t w, int16_t y, const char *const *acts, const uint32_t *cols,
                          uint8_t n, const lv_font_t *mf);
/* The footer cell that says what a turn does, named for the control the board carries: a knob turns, a keyboard's
 * arrows step. A page that says TURN on a board with no knob sends a person looking for one. */
const char *hb_sheet_turn_word(void);
/* The footer's exit cell: the gesture that goes back on this board, one phrase, from the board's family and not from
 * whatever reader happens to be attached. Same shape as the turn word, and the same three-way split the sheet's
 * BACK_WORDS carries: HOLD BACK where there is a knob, ESC BACK on a keyboard, NO BACK where there is neither. */
const char *hb_sheet_back_word(void);
int hb_sheet_head_h(void);
/* The word the head carries at its right: the page's state, as the page last drew it. Read by the harness's appcall,
 * which used to read the retired app box for the same fact. */
const char *hb_sheet_head_word(void);
/* D144: a modal page that draws its own head (the lock, the PIN entry) keeps both lines on a short panel. */
void hb_sheet_head_keep_two_lines(bool keep);
int hb_sheet_foot_h(void);
/* The band above the body for a page that has one line to say before its rows: one line of the small font plus the air
 * the body's own top padding gives a row, so the band and a row sit on the same grid and the region below it still
 * rounds to whole rows (D146). A page reserves it with hb_sheet_page_reserve() before opening the page. */
int hb_sheet_say_h(void);
/* The sentence a page draws in its band, recorded where the page draws it. A probe that must know what the page is
 * saying - the frame rule that lets a refusal line through when the page draws that refusal - reads this instead of
 * guessing from pixels. Cleared when a page opens, so it always belongs to the page on the glass. */
void hb_sheet_say_note(const char *text);
const char *hb_sheet_say_note_text(void);
/* The height of the row the page just built reserved for that sentence, 0 when it reserved none. The frame record
 * carries it so a checker can hold the drawn label to its own row: Q15 was two pages that reserved the row and drew
 * nothing in it, and a record without this number could not tell that page from one that drew it. */
int hb_sheet_say_row(void);
/* Clears both, for the pages that are not sheet pages: a launcher frame was carrying the app page's sentence. */
void hb_sheet_say_clear(void);
/* A row that is a fact, not an action: taken out of the ring and made not clickable. Every row is a focus stop and a
 * clickable object by default, which is right for a list a person walks with the ring - but a row with nothing behind it
 * is an affordance that answers nothing, which is the defect the launcher's dead stops were. A page that draws a row it
 * has not wired calls this on it. */
void hb_sheet_row_inert(lv_obj_t *row);
/* The same row, inert: for the rows a page builds in one expression and never wires. */
lv_obj_t *hb_sheet_row_static(lv_obj_t *body, const char *t, const char *d, const char *v, uint32_t vcol, bool chev);
/* The list's pitch: one row and the air under it. A page that decides how much it can show needs the same number the
 * region was rounded with, not a guess from a row's measured height. */
int hb_sheet_pitch(void);
/* The body the sheet's rows live in, so a probe presses rows where rows are and not the page's chrome. */
lv_obj_t *hb_sheet_body(void);
/* Q715: the sheet page, once. The head, the body region and the footer are the same on every page the sheet draws, so
 * they are built here and a page supplies only what it says. A page that needs its own head is a finding, not a
 * workaround: nothing below draws a second one. */
typedef struct {
    lv_obj_t *page;     /* the page's own object: the head and the footer are children of it */
    lv_obj_t *body;     /* the scrollable region between them: rows go here, in order */
    int16_t w, h;       /* the page's box */
    int16_t body_y, body_h;
} hb_sheet_page_t;
/* Opens the page: clears it, draws the sheet's head, and lays the body region between the head and the footer. */
void hb_sheet_page_reserve(int h);
/* The sheet body's scroll offset, so a probe can see a converted page move. */
int hb_sheet_scroll_px(void);
bool hb_sheet_page_up(void);
void hb_sheet_page_begin(hb_sheet_page_t *pg, lv_obj_t *parent, const char *crumb, const char *title, const char *pos);
/* Closes it: the footer, its exit cell live and marked as the page's back. */
void hb_sheet_page_foot(hb_sheet_page_t *pg, const char *const *acts, const uint32_t *cols, uint8_t n);
/* The width the page is drawn at, for a row that places its own value cell. */
/* A section word above a group of rows (PERMISSIONS, MANAGEMENT, SYSTEM). */
lv_obj_t *hb_sheet_section(lv_obj_t *body, const char *t);
/* One row of the sheet's list: the name, the line under it, and the value against the right edge. chev draws the
 * caret the drawings put in front of a value that a press acts on. */
lv_obj_t *hb_sheet_row(lv_obj_t *body, const char *t, const char *d, const char *v, uint32_t vcol, bool chev);
/* The row's value label: the one that carries the value's colour in its user data. A page that updates a value
 * after the row is built needs it, because the row's children are name, description and value in that order and
 * counting them is how a live page wrote its state into the description slot. */
lv_obj_t *hb_sheet_row_value(lv_obj_t *row);
/* The same row with a switch where the value goes: the drawing's pill, on or off, and the row takes the press. */
lv_obj_t *hb_sheet_row_switch(lv_obj_t *body, const char *t, const char *d, bool on, lv_event_cb_t cb, void *ud);
/* The page the turn reaches when the ring is on the last card, 1 when it moved. */
int hb_screen_home_turn(int dir);
/* The device lock: verify mode, or set mode which asks for the PIN twice. */
void hb_screen_lock_build(lv_obj_t *parent, bool set_mode);
void hb_lock_ui_key(uint32_t key);
/* The pad's digits and cursor, so a check asserts the state a person sees, not that pixels moved. */
void hb_lock_ui_state(char *digits, size_t n, int *cur);
/* Put the cursor back on the lock's pad: the shell attaches the group after the lock builds, which
 * leaves the group with nothing focused and every turn delivered to nobody ((Q635, closed)). */
void hb_lock_ui_focus(void);
void hb_screen_settings_build(lv_obj_t *parent);
/* Q834: the notice expires on its own, and the tick that runs the page asks it whether its time is up. */
void hb_settings_notice_tick(void);
/* Q834: the pinned notice above the settings scroller. NULL or an empty string hides it. */
void hb_ui_settings_notice(const char *text, const char *short_text);
/* Q834 on the sheet page: the strip pinned in its own band above the body, and the harness's way to press a switch. */
void hb_ui_settings_notice_at(lv_obj_t *anchor_obj, const char *text, const char *short_text, int band_h);
/* D146: the band's height, read from the band, so the page reserves what the band is instead of a sum that has to
 * keep agreeing with the padding and the face it draws with. */
int hb_ui_settings_notice_height(void);

#ifdef HB_HOST_BUILD
/* The harness reads the notice from the object that holds it: a scan for labels beginning "refused" missed the short
 * form, which is the form a narrow panel shows. */
const char *hb_ui_settings_notice_text(void);
#endif
/* Q707: the settings page's rows join the input ring while the page is up and leave it when the page is hidden. */
void hb_settings_group_enter(void);
void hb_settings_group_leave(void);

/* the token row's sentence, made checkable: the token row reads a mask, the tap reveals it for this visit, and
 * leaving the page puts the mask back. The getter is the row's own text, so a check compares what the
 * glass draws and not a second copy of the rule. */
const char *hb_settings_token_row_text(void);
void hb_settings_forget_reveal(void);
/* The capability register, drawn: the list of every claim and the detail page for
 * one. Both are generated from hb_claims.h, so neither can say more than the
 * register does. */
void hb_screen_caps_build(lv_obj_t *parent);
void hb_screen_caps_detail_build(lv_obj_t *parent, const hb_claim_t *c);
void hb_screen_boot_build(lv_obj_t *parent);
void hb_screen_boot_force_stage(int stage);
int hb_screen_boot_stage(void);
/* Q451 closed: whether the device goes on after the fail frame. The frame's copy is checked against this, and the
 * harness writes it into the frame record, so a change to the halt has to face the sentences on the glass. */
int hb_screen_boot_continues(void);

/* The recovery page. st decides the words and the colour; why is the verifier's
 * own reason, printed under them. */
void hb_screen_recovery_build(lv_obj_t *parent, hb_boot_state_t st, const char *why);
