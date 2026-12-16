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
    lv_obj_t *dot[DIGITS];
    lv_obj_t *key[12];
    lv_obj_t *klab[12];
    lv_obj_t *note;
    lv_obj_t *tries;
    lv_obj_t *msg;
} pad_t;

static pad_t s_pad;
static lv_obj_t *s_page;
static lv_obj_t *s_padobj;

static const char *const KEY_TEXT[12] = { "1", "2", "3", "4", "5", "6", "7", "8", "9", "CLR", "0", "OK" };

/* The sheet draws four dots and a keypad, not four boxes holding digits: a digit on the glass is a PIN someone
 * reads over a shoulder. A dot is filled once its digit is set and the cursor's dot is the one with the ring.
 * The keypad's accent is the key carrying the digit under the cursor, because that is the only key whose
 * highlight means anything while a knob is turning a digit. */
static void paint(pad_t *p)
{
    for (int i = 0; i < DIGITS; i++) {
        const bool set = (i < p->cur);
        const bool at = (i == p->cur);
        if (!p->dot[i]) continue;
        lv_obj_set_style_bg_color(p->dot[i], lv_color_hex(set ? HB_C_TXT : HB_C_BG2), 0);
        lv_obj_set_style_bg_opa(p->dot[i], LV_OPA_COVER, 0);
        lv_obj_set_style_border_color(p->dot[i], lv_color_hex(at ? HB_C_CYAN : HB_C_LINE), 0);
        lv_obj_set_style_border_width(p->dot[i], at ? 2 : 1, 0);
    }
    /* The page's own numbers, recorded so a comparator can compare a count with a count: the dots filled and
     * the dots there are. Drawing them and leaving the record silent is how a '2' in the sheet came to be
     * matched by the keypad's key '2'. */
    hb_ui_field_num("filled", (int)p->cur);
    hb_ui_field_num("of", DIGITS);
    const int fk = (p->d[p->cur] == 0) ? 10 : (int)(p->d[p->cur] - 1);
    hb_ui_field_num("focus", fk);
    for (int i = 0; i < 12; i++) {
        if (!p->key[i]) continue;
        const bool on = (i == fk);
        lv_obj_set_style_bg_color(p->key[i], lv_color_hex(on ? HB_C_CYAN : HB_C_BG2), 0);
        lv_obj_set_style_bg_opa(p->key[i], LV_OPA_COVER, 0);
        if (p->klab[i]) lv_obj_set_style_text_color(p->klab[i], hb_hex(on ? HB_C_BG : HB_C_TXT), 0);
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
        if (wait) { lv_obj_clear_flag(p->msg, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text_fmt(p->msg, "WAIT %u S", (unsigned)wait); return; }
        if (hb_lock_verify(pin)) {
            hb_ui_unlock_done();
            return;
        }
        lv_obj_clear_flag(p->msg, LV_OBJ_FLAG_HIDDEN);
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
        lv_obj_clear_flag(p->msg, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(p->msg, "ENTER IT AGAIN");
        paint(p);
        return;
    }
    if (strcmp(p->first, pin) != 0) {
        lv_obj_clear_flag(p->msg, LV_OBJ_FLAG_HIDDEN);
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
        lv_obj_clear_flag(p->msg, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(p->msg, "PIN SET");
        hb_ui_unlock_done();
    } else {
        lv_obj_clear_flag(p->msg, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(p->msg, "PIN REFUSED");
    }
}

/* One centred line of the small face, drawn at a given y. Every line on this page is one of these, so the
 * page cannot grow a second way of placing text. */
static lv_obj_t *page_line(lv_obj_t *parent, const char *txt, uint32_t col, const lv_font_t *ft,
                           int16_t w, int16_t m, int16_t y)
{
    lv_obj_t *l = hb_label(parent, txt, col, ft);
    lv_obj_set_width(l, (lv_coord_t)(w - 2 * m));
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(l, m, y);
    return l;
}

/* The dim cell that says the hold does nothing here, named for the control the board actually carries: a page
 * that says HOLD on a board with no knob sends a person looking for one. */
static const char *hold_off_word(void)
{
    const char *back = hb_sheet_back_word();
    if (!strcmp(back, "HOLD BACK")) return "HOLD OFF";
    if (!strcmp(back, "ESC BACK")) return "ESC OFF";
    return "NO HOLD";
}

static void build(lv_obj_t *parent, bool set_mode)
{
    const hb_fonts_t *f = hb_fonts();
    hb_ui_field_clear();
    memset(&s_pad, 0, sizeof s_pad);
    s_pad.set_mode = set_mode;

    /* The parent has not been laid out yet at build time, so ask the display when it answers zero: a width of 0
     * puts every row at 0 and the page reads as blank rather than as wrong. */
    lv_obj_update_layout(parent);
    int16_t W = (int16_t)lv_obj_get_width(parent);
    int16_t H = (int16_t)lv_obj_get_height(parent);
    if (W <= 0) W = (int16_t)lv_display_get_horizontal_resolution(lv_obj_get_display(parent));
    if (H <= 0) H = (int16_t)lv_display_get_vertical_resolution(lv_obj_get_display(parent));

    const lv_font_t *df = hb_font_for_cell(7), *sf = hb_font_for_cell(5);
    const int16_t M = 5;
    /* Modal, no back, draws its own head: it keeps both lines on a short panel (D144 rule 2 scope). Said before the
     * head is measured, because the measurement is what everything below is placed from - the opt-out stated after it
     * drew two lines and paid for one. */
    hb_sheet_head_keep_two_lines(true);
    const int16_t head_h = (int16_t)hb_sheet_head_h();
    const int16_t foot_y = (int16_t)(H - hb_sheet_foot_h());
    /* A panel under 200 px cannot carry four rows of keys and still keep the sentences that make the screen
     * honest. It draws the compact path - the dots, the note, the tries line and the lockout rule - and the
     * keypad is recorded as a per-board difference with that reason. Nothing is squeezed to fit. */
    const bool compact = (H < 200);

    /* Set mode is a different question from the verify screen and says so in the title, which is where a
     * person looks to know whether they are choosing a PIN or typing one. */
    /* Q712: the sheet draws this page under the shell's own strip, with the strip's word reading LOCKED and a dashed
     * rule band under the head. The page used to draw its own LOCKED chip over a hidden strip, which was a second
     * strip on the same glass; the word is the strip's now (hb_ui_show_lock sets it), so the page starts at the head.
     */
    const int16_t chip_h = 0;

    /* The parent is the card, and the card starts under the strip: this page's top is 0, not the strip's
     * height. The card was the whole panel once, so every offset here carried the strip and the two numbers
     * had to agree; the strip is not this page's to place. */
    hb_sheet_head(parent, W, (int16_t)(chip_h + 3), "QAREEN > LOCK", set_mode ? "SET PIN" : "ENTER PIN", NULL, df);

    /* Q712: the drawing's dashed rule band, with its two ends. A dashed border is not a thing LVGL draws, so the
     * band is a row of short segments on the top and bottom edges - which is what the drawing's dashes are - with the
     * two words inside it. The words are the drawing's own: this build does not enforce a PIN rule, and a page that
     * stayed silent about it would be the page pretending. */
    int16_t band_y = (int16_t)(head_h + 12);
    const int16_t band_h = 14;
    {
        const uint32_t ink = HB_C_LINE;
        for (int16_t x = M; x < (int16_t)(W - M); x = (int16_t)(x + 5)) {
            lv_obj_t *d1 = lv_obj_create(parent);
            lv_obj_remove_style_all(d1);
            lv_obj_set_size(d1, 3, 1);
            lv_obj_set_pos(d1, x, band_y);
            lv_obj_set_style_bg_color(d1, hb_hex(ink), 0);
            lv_obj_set_style_bg_opa(d1, LV_OPA_COVER, 0);
            lv_obj_clear_flag(d1, LV_OBJ_FLAG_SCROLLABLE);
            lv_obj_t *d2 = lv_obj_create(parent);
            lv_obj_remove_style_all(d2);
            lv_obj_set_size(d2, 3, 1);
            lv_obj_set_pos(d2, x, (lv_coord_t)(band_y + band_h - 1));
            lv_obj_set_style_bg_color(d2, hb_hex(ink), 0);
            lv_obj_set_style_bg_opa(d2, LV_OPA_COVER, 0);
            lv_obj_clear_flag(d2, LV_OBJ_FLAG_SCROLLABLE);
        }
        lv_obj_t *bl = hb_label(parent, "PIN RULE", HB_C_TXT2, sf);
        lv_obj_set_pos(bl, M + 4, (lv_coord_t)(band_y + 3));
        lv_obj_t *br = hb_label(parent, "NOT ON THIS BUILD", HB_C_TXT2, sf);
        lv_point_t bsz = { 0, 0 };
        lv_txt_get_size(&bsz, "NOT ON THIS BUILD", sf, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
        lv_obj_set_pos(br, (lv_coord_t)(W - M - 4 - bsz.x), (lv_coord_t)(band_y + 3));
    }

    /* Below the band's bottom rule, by its own edge rather than by a sum that has to agree with band_y: the band
     * is drawn at band_y with band_h, so the row under it starts at band_y + band_h + 4. The old sum put the dots at
     * 72 while the bottom rule was at 73, so the rule crossed them - the sixth instance today of a number kept in
     * two places. */
    int16_t y = (int16_t)(band_y + band_h + 4);

    /* The four dots: one per digit, filled once its digit is set, ringed where the cursor is. The digits
     * themselves are never drawn - a digit on the glass is a PIN someone reads over a shoulder. */
    {
        const int16_t d = 10, gap = 8;
        const int16_t total = (int16_t)(DIGITS * d + (DIGITS - 1) * gap);
        const int16_t x0 = (int16_t)((W - total) / 2);
        for (int i = 0; i < DIGITS; i++) {
            lv_obj_t *o = lv_obj_create(parent);
            lv_obj_remove_style_all(o);
            lv_obj_set_size(o, d, d);
            lv_obj_set_pos(o, (lv_coord_t)(x0 + i * (d + gap)), y);
            lv_obj_set_style_radius(o, LV_RADIUS_CIRCLE, 0);
            lv_obj_set_style_bg_color(o, lv_color_hex(HB_C_BG2), 0);
            lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
            lv_obj_set_style_border_color(o, lv_color_hex(HB_C_LINE), 0);
            lv_obj_set_style_border_width(o, 1, 0);
            lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
            s_pad.dot[i] = o;
        }
        y = (int16_t)(y + d + 6);
    }

    /* The count and the rule sit above the keys, on one line, the count at the left and the rule at the
     * right: they are properties of the lock and not of the mistake, so a person meets them before failing
     * rather than after. Set mode leaves them out, because they say what failing costs and a person choosing
     * a PIN for the first time is not the one they are about. */
    if (!set_mode) {
        char b[40];
        snprintf(b, sizeof b, "%u OF %u TRIES LEFT", (unsigned)hb_lock_tries_left(), (unsigned)HB_LOCK_MAX_TRIES);
        /* Half the width each: two labels that both claim the full width draw in the same pixels, and a
         * checker that compares boxes rather than glyphs is right to refuse it. */
        const int16_t half = (int16_t)((W - 2 * M) / 2);
        s_pad.tries = hb_label(parent, b, HB_C_TXT2, sf);
        lv_obj_set_width(s_pad.tries, half);
        lv_obj_set_pos(s_pad.tries, M, y);
        /* The ladder's first step is 30 s and it doubles from there (hb_lock.c); the line states the first step
         * because that is the one a person meets first. */
        /* Right-aligned inside the full width rather than placed by its own width: the label has not been laid
         * out at build time, so asking it for a width answered 0 and put it off the panel. */
        lv_obj_t *w = hb_label(parent, "AT 0 THE CONSOLE LOCKS 30 S", HB_C_TXT2, sf);
        lv_obj_set_width(w, half);
        lv_obj_set_style_text_align(w, LV_TEXT_ALIGN_RIGHT, 0);
        lv_obj_set_pos(w, (lv_coord_t)(M + half), y);
        y = (int16_t)(y + sf->line_height + 2);
    }

    /* The lines under the keys are measured from the font, not guessed: the font's line box is taller than
     * its ink, and a guessed height is how a row lands under the footer. */
    const int16_t lines_h = (int16_t)(2 * sf->line_height + 2);

    if (!compact) {
        const int16_t gw = (int16_t)(W - 2 * M);
        const int16_t gap = 3;
        const int16_t cw = (int16_t)((gw - 2 * gap) / 3);
        int16_t ch = (int16_t)((foot_y - 3 - lines_h - y - 3 * gap) / 4);
        if (ch < 12) ch = 12;
        for (int i = 0; i < 12; i++) {
            const int r = i / 3, c = i % 3;
            lv_obj_t *k = lv_obj_create(parent);
            lv_obj_remove_style_all(k);
            lv_obj_set_size(k, cw, ch);
            lv_obj_set_pos(k, (lv_coord_t)(M + c * (cw + gap)), (lv_coord_t)(y + r * (ch + gap)));
            lv_obj_set_style_bg_color(k, lv_color_hex(HB_C_BG2), 0);
            lv_obj_set_style_bg_opa(k, LV_OPA_COVER, 0);
            lv_obj_set_style_border_color(k, lv_color_hex(HB_C_LINE), 0);
            lv_obj_set_style_border_width(k, 1, 0);
            lv_obj_clear_flag(k, LV_OBJ_FLAG_SCROLLABLE);
            lv_obj_t *l = hb_label(k, KEY_TEXT[i], HB_C_TXT, sf);
            lv_obj_center(l);
            s_pad.key[i] = k;
            s_pad.klab[i] = l;
        }
        y = (int16_t)(y + 4 * ch + 3 * gap + 4);
    }

    /* The lock page's one message line, hidden until there is something to say. main's separate press hint is not
     * carried here: the branch's page names the turn in its own footer cell, which is the same sentence in the
     * place a person looks for it, so the hint would be a second line saying it again. */
    /* What a wrong PIN or a lockout has to say, on its own line above the note. It is hidden until there is
     * something to say: an empty label is a line the page draws with nothing on it. */
    s_pad.msg = hb_label(parent, "", HB_C_WARN, sf);
    lv_obj_set_width(s_pad.msg, (lv_coord_t)(W - 2 * M));
    lv_obj_set_style_text_align(s_pad.msg, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(s_pad.msg, M, y);
    lv_obj_add_flag(s_pad.msg, LV_OBJ_FLAG_HIDDEN);
    y = (int16_t)(y + sf->line_height + 1);

    /* Set mode keeps the sentence that says what this PIN does and does not protect, in the slot the verify
     * screen gives its note: the two are the same line of the page and a person only reads one of them. */
    if (!set_mode) {
        /* No hint line here. The footer names the gesture in its own cells - PRESS SET, and the turn word or NO
         * TURN - so a line above the rule saying it again is the gesture twice in the place the page puts its
         * content, and it welded the verb onto an input that may have no turn ("TURN A DIGIT" on a keypad). */
    } else {
        /* Set mode is a different screen from the one the sheet draws, and it keeps the sentence that says what
         * this PIN does and does not protect. Its box is the height the sentence takes, measured by the label
         * itself: it was set to two whole lines on every panel because the sentence wraps to two on the narrow
         * one, and on the panels where it fits one line the box claimed a line the page never drew - on the tall
         * ones that extra line reached into the footer band, so the record had the sentence and the footer in the
         * same pixels while the glass showed the sentence whole. */
        lv_obj_t *c = page_line(parent, "Four digits, entered twice. It locks this screen, not the flash.",
                                HB_C_TXT2, sf, W, M, y);
        (void)c;
    }

    /* The footer: the hold says it does nothing here, the press is what sets a digit, the turn is what changes
     * it. The middle cell is the only live one, and the colour says so. */
    {
        char turn_cell[24];
        const char *tw = hb_sheet_turn_word();
        /* Q-sheet: a board with no turn says only that. "NO TURN DIGIT" welds the verb onto an input that has no
         * turn, which is the defect main fixed on its own hint line; the fix belongs here now that the footer is
         * where the turn is named. */
        if (!strcmp(tw, "NONE") || !strcmp(tw, "NO TURN")) snprintf(turn_cell, sizeof turn_cell, "%s", tw);
        else snprintf(turn_cell, sizeof turn_cell, "%s DIGIT", tw);
        const char *acts[3] = { hold_off_word(), "PRESS SET", turn_cell };
        const uint32_t cols[3] = { HB_C_TXT2, HB_C_BLUE, HB_C_TXT2 };
        hb_sheet_footer(parent, W, foot_y, acts, cols, 3, df);
    }

    /* One object takes the keys: the pad itself. It joins the focus group and holds focus while the screen is
     * up. It is placed over the pad's own area rather than over the whole page, so a press is the pad's press. */
    s_padobj = lv_obj_create(parent);
    lv_obj_remove_style_all(s_padobj);
    lv_obj_set_size(s_padobj, (lv_coord_t)(W - 2 * M), (lv_coord_t)(foot_y - head_h - 4));
    lv_obj_set_pos(s_padobj, M, (lv_coord_t)(head_h + 2));
    lv_obj_add_flag(s_padobj, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(s_padobj, LV_OBJ_FLAG_SCROLLABLE);
    /* D150: the pad's catcher is a hit-area, not a box drawn over the page: it takes the keys and paints nothing
     * (no style at all, so no background, border, shadow or outline, and no draw event). The role says which job it
     * does; the record proves the second half, and a hit-area that paints is a finding. */
    hb_ui_role(s_padobj, "hit-area");
    lv_obj_add_event_cb(s_padobj, key_cb, LV_EVENT_KEY, &s_pad);
    lv_obj_add_event_cb(s_padobj, click_cb, LV_EVENT_CLICKED, &s_pad);

    lv_group_t *g = hb_ui_group();
    if (g) { lv_group_add_obj(g, s_padobj); lv_group_focus_obj(s_padobj); }
    /* The focused object gets the detent before the group does: in edit mode LVGL sends a turn to the focused
     * object as LEFT/RIGHT instead of moving the focus, which is what a four-digit pad with one object in the
     * group needs. Cleared when the pad is deleted, so the next page keeps its own navigation. */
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
