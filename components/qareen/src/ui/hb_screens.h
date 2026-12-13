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
const char *hb_screen_home_more_key(void);
bool hb_screen_home_card_box(int i, int kind, int *x1, int *y1, int *x2, int *y2);
int hb_screen_home_card_count(void);
/* The sheet's head and footer as the launcher draws them, for the app pages built the sheet's way. */
void hb_sheet_head(lv_obj_t *parent, int16_t w, int16_t y, const char *crumb, const char *title, const char *pos,
                    const lv_font_t *mf);
void hb_sheet_footer(lv_obj_t *parent, int16_t w, int16_t y, const char *const *acts, const uint32_t *cols, uint8_t n,
                     const lv_font_t *mf);
/* The footer cell that says what a turn does, named for the control the board carries: a knob turns, a keyboard's
 * arrows step. A page that says TURN on a board with no knob sends a person looking for one. */
const char *hb_sheet_turn_word(void);
int hb_sheet_head_h(void);
int hb_sheet_foot_h(void);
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
#ifdef HB_HOST_BUILD
/* The harness reads the notice from the object that holds it: a scan for labels beginning "refused" missed the short
 * form, which is the form a narrow panel shows. */
const char *hb_ui_settings_notice_text(void);
#endif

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
