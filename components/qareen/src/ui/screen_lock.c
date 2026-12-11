#include "hb_screens.h"
#include "hb_theme.h"
#include "hb_widgets.h"
#include "hb_ui.h"
#include "hb_lock.h"
#include "hb_effect.h"
#include <stdio.h>
#include <string.h>

// Four digits, one knob. Turn changes the digit under the cursor, press moves to
// the next box and submits on the last one. Nothing here is a secret: the PIN is
// held only long enough to hash it.

#define DIGITS 4

typedef struct {
    uint8_t d[DIGITS];
    uint8_t cur;
    uint8_t stage;          // set mode: 0 = first entry, 1 = confirm
    char first[DIGITS + 1];
    bool set_mode;
    lv_obj_t *box[DIGITS];
    lv_obj_t *lab[DIGITS];
    lv_obj_t *msg;
} pad_t;

static pad_t s_pad;
static lv_obj_t *s_page;
static lv_obj_t *s_padobj;

static void paint(pad_t *p)
{
    for (int i = 0; i < DIGITS; i++) {
        char b[2] = { (char)('0' + p->d[i]), 0 };
        lv_label_set_text(p->lab[i], b);
        bool at = (i == p->cur);
        lv_obj_set_style_border_color(p->box[i], lv_color_hex(at ? HB_C_CYAN : HB_C_LINE), 0);
        lv_obj_set_style_border_width(p->box[i], at ? 2 : 1, 0);
    }
}

static void submit(void);

static void handle_key(pad_t *p, uint32_t k)
{
    /* A detent arrives as LEFT/RIGHT, not NEXT/PREV. On an encoder board LVGL turns a turn into focus
     * movement and only sends a key to the focused object while the group is in edit mode, and what it
     * sends there is LEFT/RIGHT (components/lvgl/src/indev/lv_indev.c:1059-1075). The pad answered
     * NEXT/PREV only, which is the keypad's key, so the knob turned on the lock and the digits never
     * moved - 0 of 54,400 pixels on t-embed-cc1101, the board this is built for, whose only input is
     * that knob. Both spellings are accepted because both are real inputs on the boards that carry
     * either. */
    if (k == LV_KEY_NEXT || k == LV_KEY_RIGHT) { p->d[p->cur] = (uint8_t)((p->d[p->cur] + 1) % 10); paint(p); }
    else if (k == LV_KEY_PREV || k == LV_KEY_LEFT) { p->d[p->cur] = (uint8_t)((p->d[p->cur] + 9) % 10); paint(p); }
    /* A press moves the cursor, and submits only from the last box. LVGL sets LV_KEY_ENTER for an
     * encoder before every read (components/lvgl/src/indev/lv_indev.c:185-187), so one press arrives
     * here as ENTER and as a click; mapping ENTER to submit() made submit win, and the pad could then
     * spell only one non-zero digit followed by zeros - 1000, 2000, 9000 - because every press after
     * the first was a PIN attempt. A PIN like 1379 could be set and never entered, which is a one-way
     * door on a device whose only input is the knob. */
    else if (k == LV_KEY_ENTER) {
        if (p->cur + 1 < DIGITS) { p->cur++; paint(p); }
        else submit();
    }
}

static void key_cb(lv_event_t *e)
{
    handle_key((pad_t *)lv_event_get_user_data(e), lv_event_get_key(e));
}

/* The lock is the only page that turns edit mode on, and it must not leak: the pad's own deletion is the
 * one event every way out of this screen passes through. */
static void pad_delete_cb(lv_event_t *e)
{
    (void)e;
    lv_group_t *g = hb_ui_group();
    if (g) lv_group_set_editing(g, false);
    s_padobj = NULL;
}

static void click_cb(lv_event_t *e)
{
    pad_t *p = (pad_t *)lv_event_get_user_data(e);
    if (p->cur + 1 < DIGITS) { p->cur++; paint(p); }
    else submit();
}

static void submit(void)
{
    pad_t *p = &s_pad;
    char pin[DIGITS + 1];
    for (int i = 0; i < DIGITS; i++) pin[i] = (char)('0' + p->d[i]);
    pin[DIGITS] = 0;

    if (!p->set_mode) {
        uint32_t wait = hb_lock_wait_s();
        if (wait) { lv_label_set_text_fmt(p->msg, "WAIT %u S", (unsigned)wait); return; }
        if (hb_lock_verify(pin)) {
            hb_ui_unlock_done();
            return;
        }
        lv_label_set_text_fmt(p->msg, "WRONG PIN, %u LEFT", (unsigned)hb_lock_tries_left());
        memset(p->d, 0, sizeof p->d);
        p->cur = 0;
        paint(p);
        return;
    }

    if (p->stage == 0) {
        memcpy(p->first, pin, sizeof pin);
        p->stage = 1;
        memset(p->d, 0, sizeof p->d);
        p->cur = 0;
        lv_label_set_text(p->msg, "ENTER IT AGAIN");
        paint(p);
        return;
    }
    if (strcmp(p->first, pin) != 0) {
        lv_label_set_text(p->msg, "DID NOT MATCH, START AGAIN");
        p->stage = 0;
        memset(p->d, 0, sizeof p->d);
        p->cur = 0;
        paint(p);
        return;
    }
    if (hb_lock_set(pin) == HB_OK) {
        /* No state change without a record: this is the most security-relevant local action on the
         * device, and it used to leave nothing in the case file - someone could set a PIN and the
         * record could not show it happened. No gate applies because there is no scope to ask for:
         * it is an act by whoever holds the device, with no target and no radio, so the reason is the
         * defined one and a reader can count these.
         *
         * Q448 closed: this record claimed proved:true beside the sentence "the PIN's hash is in the config
         * and unlocks". Neither half was observed. hb_lock_set writes the salt and the hash and
         * reports whether those writes returned; nothing reads them back, and nothing here proves the
         * device unlocks with that PIN. A record that says an observation happened when none did is
         * the failure the field exists to prevent, so it says false and names why it was not gated. */
        hb_effect_proof_t proof;
        memset(&proof, 0, sizeof proof);
        hb_effect_proof_set(&proof, false, "no-gate", HB_NOGATE_LOCAL_DEVICE);
        hb_effect_record_ungated(HB_EFFECT_LOCK_SET, 0, "ui:lock-set", HB_OK, &proof);
        memset(p->first, 0, sizeof p->first);
        lv_label_set_text(p->msg, "PIN SET");
        hb_ui_unlock_done();
    } else {
        lv_label_set_text(p->msg, "PIN REFUSED");
    }
}

static void build(lv_obj_t *parent, bool set_mode)
{
    const hb_fonts_t *f = hb_fonts();
    memset(&s_pad, 0, sizeof s_pad);
    s_pad.set_mode = set_mode;

    // 400 px is the widest this card ever wants to be, not the width it always
    // gets: centred on a 320 px panel it hung 40 px off each side and every line
    // inside it went with it (Q42). It takes the panel width when the panel is
    // narrower than 400.
    /* The height was a fixed 250 px, and on the cardputer's 240x135 panel a 250 px card centred at -10
     * starts at y = -68: the title and the line that says what the PIN does were laid out above the top of
     * the panel, and SCROLLABLE was cleared, so nothing could bring them back. The operator saw the digit
     * boxes and never saw what he was being asked to type. The card takes the height of what it holds now,
     * with the panel as a ceiling, and scrolls rather than clipping its own title off the top if the
     * content ever exceeds the ceiling. */
    lv_obj_t *card = hb_card(parent, 400, LV_SIZE_CONTENT, false);
    bool tight = false;
    {
        // The parent has not been laid out yet at build time, so ask the display,
        // not the parent, for the width: lv_obj_get_content_width() answers 0 here.
        const lv_coord_t pw = lv_display_get_horizontal_resolution(lv_obj_get_display(parent)) - 8;
        if (pw > 0 && pw < 400) lv_obj_set_width(card, pw);
        const lv_coord_t ph = lv_display_get_vertical_resolution(lv_obj_get_display(parent)) - 8;
        if (ph > 0) lv_obj_set_style_max_height(card, ph, 0);
        /* A 135 px panel has 127 px for a card whose rows want 155: the title, the line that says what the
         * PIN does, the four digit boxes and the line that says how to work them. The padding and the gaps
         * are what a short panel can give up, and giving them up is what keeps every row whole instead of
         * cutting the boxes at the card's edge. Measured on the cardputer frame: 8 + 26 + 4 + 29 + 4 + 26 +
         * 4 + 14 + 8 = 123 px, against 127 available. */
        if (ph > 0 && ph < 170) {
            lv_obj_align(card, LV_ALIGN_CENTER, 0, 0);
            /* An explicit height here, not LV_SIZE_CONTENT: the content-sized card measured its column
             * before the digit row had laid itself out and came out short, so the boxes were still cut. On a
             * short panel the card takes the panel's own height and the rows inside it are the compact
             * ones. */
            lv_obj_set_height(card, ph);
            tight = true;
        }
    }
    // A real surface, so the screen reads as a card and not as floating text.
    lv_obj_set_style_bg_color(card, lv_color_hex(HB_C_BG2), 0);
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(card, lv_color_hex(HB_C_LINE), 0);
    lv_obj_set_style_border_width(card, 1, 0);
    /* The -10 px is a nudge on a panel with room to spare. On a short panel it is the difference between a
     * card that starts inside the screen and one that starts above it, so the compact card sits at 0. */
    lv_obj_align(card, LV_ALIGN_CENTER, 0, tight ? 0 : -10);
    /* The padding is set here and not earlier because these are the lines that own it: a compact value
     * written above them was overwritten by the board-with-room value, which is how the card still came out
     * 20 px taller than the panel it was capped to. */
    lv_obj_set_style_pad_all(card, tight ? 6 : 18, 0);
    // A column, so nothing overlaps the title: the labels size themselves and the
    // card lays them out.
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(card, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(card, tight ? 3 : 8, 0);
    lv_obj_set_scroll_dir(card, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(card, LV_SCROLLBAR_MODE_AUTO);
    /* The bar is styled here as well as enabled. AUTO with no LV_PART_SCROLLBAR style draws whatever LVGL's
     * default is, which on this theme is nothing a person can see: the container can scroll and looks complete.
     * The four lines below are the ones the settings page and the capability list already use, so a bar on this
     * screen is the product's bar and not a default nobody chose. Measured before this: the card does not
     * overflow on any of the five panels (scroll bottom 0 or negative, scroll top 0), so no bar appears today -
     * the style is what makes the day it does overflow visible instead of silent. */
    lv_obj_set_style_width(card, 4, LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_color(card, hb_hex(HB_C_TXT2), LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_opa(card, LV_OPA_70, LV_PART_SCROLLBAR);
    lv_obj_set_style_radius(card, 0, LV_PART_SCROLLBAR);

    lv_obj_t *t1 = hb_label(card, set_mode ? "SET PIN" : "LOCKED", HB_C_TXT, f->f_xl);
    lv_obj_set_width(t1, lv_pct(100));
    lv_obj_set_style_text_align(t1, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_t *t2 = hb_label(card, set_mode ? "Four digits, entered twice. It locks this screen, not the flash."
                                           : hb_lock_claim(), HB_C_TXT2, f->f_xs);
    lv_obj_set_width(t2, lv_pct(100));
    lv_obj_set_style_text_align(t2, LV_TEXT_ALIGN_CENTER, 0);

    lv_obj_t *row = lv_obj_create(card);
    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, LV_SIZE_CONTENT, tight ? 34 : 62);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(row, 10, 0);
    lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);

    /* The keys are as wide as the card can hold, not a flat 50 px: four of them
     * with three gaps need 230 px and a 170 px panel leaves 126 inside the card,
     * so the first and last digit sat off the panel at x=-13 and x=167 (Q42). */
    lv_coord_t cw = lv_obj_get_width(card) - 36;   // the card's 18 px pad, both sides
    if (cw <= 0) cw = lv_display_get_horizontal_resolution(lv_obj_get_display(card)) - 44;
    lv_coord_t bw = (cw - 3 * 10) / DIGITS;
    if (bw > 50) bw = 50;
    if (bw < 20) bw = 20;
    for (int i = 0; i < DIGITS; i++) {
        lv_obj_t *b = lv_obj_create(row);
        lv_obj_remove_style_all(b);
        /* The box is the tallest thing on the card, so on a short panel it is where the height is: 58 px of
         * box plus a title, a hint and an instruction is 147 px on a screen that has 127, and the boxes were
         * the rows that ran off the bottom. The digit is the large face on a board with room and the medium
         * one here, which keeps the box at 34 px and every row whole. */
        lv_obj_set_size(b, bw, tight ? 34 : 58);
        lv_obj_set_style_bg_color(b, lv_color_hex(HB_C_BG2), 0);
        lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
        lv_obj_set_style_border_color(b, lv_color_hex(HB_C_LINE), 0);
        lv_obj_set_style_border_width(b, 1, 0);
        lv_obj_t *l = hb_label(b, "0", HB_C_TXT, tight ? f->f_lg : f->f_xl);
        lv_obj_center(l);
        s_pad.box[i] = b;
        s_pad.lab[i] = l;
    }

    /* The input's name, then the verb: "TURN A DIGIT" welded a verb onto the input and claimed a knob on a board
     * that has arrow keys. A board with no reader has nothing to turn, so it says only what the press does. */
    const char *tw = hb_sheet_turn_word();
    char hint[40];
    if (strstr(tw, "NO TURN")) snprintf(hint, sizeof hint, "%s", "PRESS TO MOVE");
    else snprintf(hint, sizeof hint, "%s, PRESS TO MOVE", tw);
    s_pad.msg = hb_label(card, hint, HB_C_TXT2, f->f_xs);
    lv_obj_set_width(s_pad.msg, lv_pct(100));
    lv_obj_set_style_text_align(s_pad.msg, LV_TEXT_ALIGN_CENTER, 0);

    // One object takes the keys: the pad itself. It joins the focus group and
    // holds focus while the screen is up.
    // A transparent catch-all over the digit row: it takes the keys so the knob
    // does not have to be over a particular box.
    s_padobj = lv_obj_create(card);
    lv_obj_remove_style_all(s_padobj);
    lv_obj_set_size(s_padobj, 240, 62);
    lv_obj_add_flag(s_padobj, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_add_flag(s_padobj, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(s_padobj, key_cb, LV_EVENT_KEY, &s_pad);
    lv_obj_add_event_cb(s_padobj, click_cb, LV_EVENT_CLICKED, &s_pad);

    lv_group_t *g = hb_ui_group();
    if (g) { lv_group_add_obj(g, s_padobj); lv_group_focus_obj(s_padobj); }
    /* The focused object gets the detent before the group does: in edit mode LVGL sends a turn to the
     * focused object as LEFT/RIGHT instead of moving the focus, which is what a four-digit pad with one
     * object in the group needs. Cleared when the pad is deleted, so the next page keeps its own
     * navigation. */
    if (g) lv_group_set_editing(g, true);
    lv_obj_add_event_cb(s_padobj, pad_delete_cb, LV_EVENT_DELETE, NULL);
    paint(&s_pad);
    (void)s_page;
}

void hb_screen_lock_build(lv_obj_t *parent, bool set_mode) { build(parent, set_mode); }

// For the harness: feed the pad the same events a knob produces.
/* Put the cursor back on the pad. The lock page focuses it when it builds, but the shell attaches
 * the group afterwards, which leaves nothing focused - and a group with no focused object delivers
 * a turn to nobody, so the screen takes no input ((Q635, closed)). */
void hb_lock_ui_focus(void)
{
    lv_group_t *g = hb_ui_group();
    if (g && s_padobj) { lv_group_focus_obj(s_padobj); lv_group_set_editing(g, true); }
}

/* The pad's state, so a check can assert what a person would see rather than that some pixels
 * changed: the digits, and which one the cursor is on. A repaint of a highlight is not a digit
 * turning, and 155 pixels cannot tell the two apart (Q635, closed) - the lesson one level down. */
void hb_lock_ui_state(char *digits, size_t n, int *cur)
{
    if (digits && n) {
        size_t k = 0;
        for (int i = 0; i < DIGITS && k + 1 < n; i++) digits[k++] = (char)('0' + s_pad.d[i]);
        digits[k] = 0;
    }
    if (cur) *cur = s_pad.cur;
}

void hb_lock_ui_key(uint32_t key)
{
    if (!s_padobj) return;
    if (key == LV_KEY_ENTER) { if (s_pad.cur + 1 < DIGITS) { s_pad.cur++; paint(&s_pad); } else submit(); }
    else handle_key(&s_pad, key);
}
