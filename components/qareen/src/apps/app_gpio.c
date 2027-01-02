#include "hb_apps.h"
#include "hb_hal.h"
#include "hb_effect.h"
#include "hb_screens.h"
#include "hb_ui.h"
#include <stdio.h>

/* GPIO, built on the app box. This is the small-options case on purpose: five
 * rows, two of them actions, no content region. Everything a person can do to
 * the pin is visible at once on every board, and nothing is a menu away. */

static lv_obj_t *s_box;
static lv_obj_t *s_page;
static lv_obj_t *s_parent;
static char s_state[24] = "IDLE";
static uint32_t s_state_col = HB_C_TXT2;
static char s_say[96] = "";
static uint32_t s_say_col = HB_C_TXT2;
static void page_fill(void);
static int s_pin = 5;
static int s_level;

/* Roles, not numbers (N1). The board answers which pin a role is, or -1 when it
 * has no such thing, so there is no int here to go stale against a board's
 * wiring: {4,5,6,7} were the keyboard matrix on one board and the panel's reset,
 * chip select and data/command lines on another. */
static const hb_pin_role_t ROLES[] = { HB_ROLE_GPIO_A, HB_ROLE_GPIO_B, HB_ROLE_GPIO_C, HB_ROLE_GPIO_D };
#define ROLE_COUNT ((int)(sizeof ROLES / sizeof ROLES[0]))
static int s_role_i = -1;   // the role we hold, -1 when we hold none
/* The box keeps the pointer it is given, not a copy, so the strings it draws must
 * outlive this frame: two stack buffers here were read back as "@@WU" once the
 * frame was gone, and then as a wild pointer. */
static char s_pinval[24];
static char s_held[16];
static char s_why[96];

/* The sheet's equivalents of the box's three setters. The page is rebuilt on every change, which is what the box did
 * by repainting the row it owned; the difference is that the head, the rows and the line under them are one build, so
 * they cannot disagree about which state they are showing. */
static void say(const char *text, uint32_t color)
{
    snprintf(s_say, sizeof s_say, "%s", text);
    s_say_col = color;
    page_fill();
}

static void set_state(const char *word, uint32_t color)
{
    snprintf(s_state, sizeof s_state, "%s", word);
    s_state_col = color;
    page_fill();
}

/* The same, with a short form for the narrow panel: a sentence has to end, and
 * the box measures which of the two fits rather than cutting one to "...". */
static void say2(const char *wide, const char *narrow, uint32_t color)
{
    const bool narrow_board = lv_display_get_horizontal_resolution(NULL) < 220;
    snprintf(s_say, sizeof s_say, "%s", narrow_board ? narrow : wide);
    s_say_col = color;
    page_fill();
}

static void set_level_text(void)
{
    page_fill();
}

/* Take the next claimable role, giving back the one we hold. A refused claim
 * names its holder rather than showing a pin the board is already using. */
static bool claim_next(void)
{
    for (int step = 1; step <= ROLE_COUNT; step++) {
        const int i = (s_role_i + step + ROLE_COUNT) % ROLE_COUNT;
        int pin = -1;
        const hb_result_t r = hb_hal_pin_claim_role(ROLES[i], "gpio", &pin);
        if (r == HB_OK) {
            if (s_role_i >= 0) hb_hal_pin_release_role(ROLES[s_role_i], "gpio");
            s_role_i = i;
            s_pin = pin;
            return true;
        }
    }
    return false;
}

static void pin_cb(lv_event_t *e)
{
    (void)e;
    if (!claim_next()) {
        const char *holders[2] = { NULL };
        const int n = hb_hal_pin_claimed_list(NULL, holders, 2);
        snprintf(s_why, sizeof s_why, "No free pin: %.24s holds the rest.",
                 (n > 0 && holders[0]) ? holders[0] : "the board");
        say2(s_why, "No free pin", HB_C_WARN);
        return;
    }
    snprintf(s_pinval, sizeof s_pinval, "GPIO %d", s_pin);
    // The level shown belongs to the pin that was read, so changing the pin
    // clears it rather than leaving the previous pin's value on screen under a
    // new pin's name.
    s_level = 0;
    set_level_text();
    say2("Pin changed. Nothing read yet.", "Pin changed; not read", HB_C_TXT2);
}

/* The drive, as an effect body: the pin moves inside the gate rather than after
 * it. This used to call hb_hal_gpio_write() and then hb_effect_record(), which
 * wrote a record describing an action nothing had authorised - the effects table
 * said the drive was gated and the code recorded it as if it had been (Q41). */
static int s_pending;   // the level this press would drive, not yet shown

static hb_result_t body_drive(void *ctx, hb_effect_proof_t *p)
{
    (void)ctx;
    /* A19: the config and the write answer, and both were discarded. The proof was the read-back alone, so a write that
     * failed on a pin that already sat at the level it was asked for read as proved - the record said the device drove a
     * pin it never drove. The read-back is still the evidence; what changed is that it can no longer stand in for the
     * write it is supposed to be evidence of. */
    const hb_result_t cfg = hb_hal_gpio_config(s_pin, true);
    const hb_result_t wr = cfg == HB_OK ? hb_hal_gpio_write(s_pin, s_pending) : cfg;
    // A drive that returned success is not a pin that moved. Read it back and
    // report what the pin actually says: evidence as an observation rather than a
    // return code.
    int back = -1;
    const bool read_ok = hb_hal_gpio_read(s_pin, &back) == HB_OK;
    char obs[64];
    snprintf(obs, sizeof(obs), "pin=%d wrote=%d cfg=%s write=%s read=%d", s_pin, s_pending ? 1 : 0,
             hb_result_name(cfg), hb_result_name(wr), back);
    hb_effect_proof_set(p, cfg == HB_OK && wr == HB_OK && read_ok && back == (s_pending ? 1 : 0), "read-back", obs);
    if (cfg != HB_OK) return cfg;
    if (wr != HB_OK) return wr;
    return read_ok ? HB_OK : HB_ERR_NO_HW;
}

#ifdef HB_HOST_BUILD
/* A19: the body's evidence rule, driven without the gate - what is being measured here is what the proof says about a
 * write, not whether the write was allowed. */
void hb_app_gpio_test_drive(int pin, int pending, bool *proved, int *result)
{
    s_pin = pin;
    s_pending = pending;
    hb_effect_proof_t p;
    memset(&p, 0, sizeof p);
    const hb_result_t r = body_drive(NULL, &p);
    if (proved) *proved = p.proved;
    if (result) *result = (int)r;
}
#endif

static void drive_cb(lv_event_t *e)
{
    (void)e;
    /* The level flips only if the gate allowed the drive. It used to flip first and
     * be written to the row before the refusal branch, so a refused drive showed
     * "Level 1" beside a REFUSED chip on a pin that was never driven (Q80). */
    s_pending = s_level ? 0 : 1;
    hb_gate_decision_t d = HB_GATE_ALLOW;
    const hb_result_t r = hb_effect_run_gated(HB_EFFECT_GPIO_DRIVE, 0, HB_AUTH_SCOPE_TOKEN, "gpio", body_drive, NULL, &d);
    if (d != HB_GATE_ALLOW) {
        say(hb_gate_decision_name(d), HB_C_WARN);
        set_state("REFUSED", HB_C_WARN);
        return;
    }
    /* The gate allowed it, so the intent is committed: s_level is what this press
     * meant, and the row shows it. When the read-back disagrees the footer is where
     * the evidence goes ("Driven, but the pin did not read back") - s_level is intent,
     * the footer carries what the pin actually said. Do not "fix" this by refusing to
     * update the row: the drive did happen, and a row that pretends otherwise hides it. */
    s_level = s_pending;
    set_level_text();
    char b[64];
    snprintf(b, sizeof(b), "GPIO %d driven %s", s_pin, s_level ? "high" : "low");
    say(r == HB_OK ? b : "Driven, but the pin did not read back",
        r == HB_OK ? HB_C_OK : HB_C_WARN);
    set_state("DRIVEN", HB_C_OK);
}

static void read_cb(lv_event_t *e)
{
    (void)e;
    int lvl = 0;
    /* The return value used to be discarded and lvl was assigned whatever the HAL left
     * in it, so a read that failed was shown as a level: the fake HAL returns -1 for a
     * refused read, so the row read "GPIO 5 reads -1" - a number that is not a pin level -
     * with the state chip reading READ. (0 was only what appeared when the HAL left the
     * value untouched; the defect is the row printing a level for a read that did not
     * happen.) The Sensors app says "read failed" in red for the same case, and this is
     * the same fact (Q81). */
    if (s_pin < 0 || hb_hal_gpio_config(s_pin, false) != HB_OK) {
        say2("No pin to read: this board exposes none.", "No pin", HB_C_WARN);
        set_state("NO PIN", HB_C_WARN);
        return;
    }
    const hb_result_t rr = hb_hal_gpio_read(s_pin, &lvl);
    if (rr != HB_OK) {
        say2("Read failed: the pin did not answer.", "read failed", HB_C_DANGER);
        set_state("FAILED", HB_C_DANGER);
        return;
    }
    s_level = lvl;
    set_level_text();
    char b[64];
    snprintf(b, sizeof(b), "GPIO %d reads %d", s_pin, lvl);
    say(b, HB_C_TXT);
    set_state("READ", HB_C_TXT);
}

static void page_fill(void)
{
    const int16_t W = (int16_t)lv_display_get_horizontal_resolution(NULL);
    const int16_t H = (int16_t)(lv_display_get_vertical_resolution(NULL) - HB_STRIP_H);
    const lv_font_t *df = hb_font_for_cell(7);
    const int16_t foot_h = (int16_t)hb_sheet_foot_h();
    const int16_t foot_y = (int16_t)(H - foot_h);
    const bool free_pin = s_pin >= 0;

    /* What the page just did goes first, above the rows: a sentence under six rows is a sentence nobody reads, and
     * after a press it is the page's answer - the same rule the logs page carries for its status lines.
     *
     * It goes in the sheet's notice band, not in the body. As a body child it was a 13 px object in a list whose pitch
     * is 24, so it pushed the last row past the region's bottom edge: the READ row lost its bottom 9 px on the read and
     * refused frames. The band is reserved before the body is measured (D146), so the region is rounded to whole rows
     * after the line has been paid for, and the rows keep their pitch - the page pays for its answer, not the row
     * under it. */
    int16_t say_h = 0;
    if (s_say[0]) {
        /* The band is as tall as the sentence needs, measured at the width it will be drawn at, and never shorter than
         * one line: the no-pin sentence names the holder and is longer than the line the other states say, and a band
         * sized for one line cut it. The body still rounds to whole rows below it, so a two-line band costs the page a
         * row's worth of list rather than cutting the last row. */
        lv_point_t sz;
        lv_txt_get_size(&sz, s_say, hb_font_for_cell(5), 0, 0, (lv_coord_t)(W - 14), LV_TEXT_FLAG_NONE);
        say_h = (int16_t)(sz.y + 5);
        const int16_t one = (int16_t)hb_sheet_say_h();
        if (say_h < one) say_h = one;
    }
    if (say_h) hb_sheet_page_reserve(say_h);
    hb_sheet_page_t pg;
    hb_sheet_page_begin(&pg, s_parent, "QAREEN > LAB > GPIO", "GPIO", s_state);
    s_page = pg.page;
    lv_obj_t *body = pg.body;

    if (say_h) {
        lv_obj_t *w = hb_label(pg.page, s_say, s_say_col, hb_font_for_cell(5));
        lv_label_set_long_mode(w, LV_LABEL_LONG_WRAP);
        lv_obj_set_pos(w, 5, (lv_coord_t)(pg.body_y - say_h));
        lv_obj_set_size(w, (lv_coord_t)(W - 10), say_h);
        lv_obj_set_style_pad_left(w, 2, 0);
        lv_obj_set_style_pad_top(w, 1, 0);
        hb_sheet_say_note(s_say);
    }

    /* The same six rows the box drew, in the same order: what the pin is, what it is set to, and the two actions. */
    {
        lv_obj_t *r = hb_sheet_row(body, "PIN", free_pin ? "The role this page holds" : "Nothing free to hold",
                                   free_pin ? s_pinval : "none free",
                                   free_pin ? HB_C_BLUE : HB_C_WARN, free_pin);
        if (r && free_pin) { lv_obj_add_flag(r, LV_OBJ_FLAG_CLICKABLE); lv_obj_add_event_cb(r, pin_cb, LV_EVENT_CLICKED, NULL); }
        else hb_sheet_row_inert(r);
    }
    /* Three rows that are facts about the pin, not things to press: out of the ring, so the ring stops only where a
     * press does something. They were clickable by default - every row is - and a press on them answered nothing. */
    hb_sheet_row_static(body, "DIRECTION", "An output while driving, an input while reading",
                        free_pin ? "action" : "locked", free_pin ? HB_C_TXT2 : HB_C_DISABLED, false);
    hb_sheet_row_static(body, "PULL", "Not exposed by this build", "locked", HB_C_DISABLED, false);
    hb_sheet_row_static(body, "LEVEL", "What the page last drove or read", free_pin ? (s_level ? "1" : "0") : "locked",
                        free_pin ? HB_C_TXT : HB_C_DISABLED, false);
    {
        lv_obj_t *d = hb_sheet_row(body, "DRIVE", "Move the pin, inside the gate", free_pin ? "toggle" : "locked",
                                   free_pin ? HB_C_BLUE : HB_C_DISABLED, free_pin);
        if (d && free_pin) { lv_obj_add_flag(d, LV_OBJ_FLAG_CLICKABLE); lv_obj_add_event_cb(d, drive_cb, LV_EVENT_CLICKED, NULL); }
        else hb_sheet_row_inert(d);
    }
    {
        lv_obj_t *r = hb_sheet_row(body, "READ", "Sample the pin and show what it says", free_pin ? "sample" : "locked",
                                   free_pin ? HB_C_BLUE : HB_C_DISABLED, free_pin);
        if (r && free_pin) { lv_obj_add_flag(r, LV_OBJ_FLAG_CLICKABLE); lv_obj_add_event_cb(r, read_cb, LV_EVENT_CLICKED, NULL); }
        else hb_sheet_row_inert(r);
    }

    {
        const char *acts[2] = { hb_sheet_back_word(), hb_sheet_turn_word() };
        const uint32_t cols[2] = { HB_C_TXT2, HB_C_TXT2 };
        hb_sheet_footer_back(pg.page, W, foot_y, acts, cols, 2, df);
    }
}

static lv_obj_t *view(lv_obj_t *parent)
{
    /* The sheet's page covers the app's own chrome: its head is the only header. The box is not built any more - the
     * page is the whole surface - but the callbacks keep their shape and the logic that decides what to say is the
     * same logic, now writing into the page's own state. */
    hb_ui_app_chrome_hide(true);
    hb_ui_declare_back_place("footer");
    s_parent = parent;
    s_page = NULL;
    page_fill();

    s_role_i = -1;
    s_pin = -1;
    if (!claim_next()) {
        int pins[8] = { 0 };
        const char *own[8] = { NULL };
        const int n = hb_hal_pin_claimed_list(pins, own, 8);
        snprintf(s_pinval, sizeof s_pinval, "none free");
        snprintf(s_held, sizeof s_held, "%s", own[0] ? own[0] : "the board");
        /* One holder is the common case, and the sentence the box carried read "and 0 others belong to the board" for
         * it. Now that this sentence is the page's only explanation, it has to be true in both cases: his own wording
         * for the many, his own wording from the refused claim for the one. */
        if (n > 1) snprintf(s_why, sizeof s_why, "No free pin: %.24s and %d others belong to the board.",
                            own[0] ? own[0] : "the header", n - 1);
        else snprintf(s_why, sizeof s_why, "No free pin: %.24s holds the rest.", own[0] ? own[0] : "the board");
        /* The sentence that names the holder is the band, which is where every other state puts its explanation: the
         * page had a HELD BY row for it and seven rows where the other states have six, so the last row paid for the
         * seventh. Rows stay six in every state now and the sentence does the varying. */
        say2(s_why, "No free pin", HB_C_WARN);
        set_state("NO PIN", HB_C_WARN);
        return s_page;
    }
    snprintf(s_pinval, sizeof s_pinval, "GPIO %d", s_pin);
    say2("Idle: nothing driven, nothing read.", "Idle; nothing driven", HB_C_TXT2);
    set_state("IDLE", HB_C_TXT2);
    return s_page;
}

static void stop(void)
{
    // Leaving the app must not leave a pin driven by a screen that is gone, and
    // must not keep a claim the next app cannot see the owner of.
    if (s_pin >= 0) hb_hal_gpio_config(s_pin, false);
    if (s_role_i >= 0) hb_hal_pin_release_role(ROLES[s_role_i], "gpio");
    s_role_i = -1;
    s_pin = -1;
    s_box = NULL;
}

static const hb_app_t APP = {
    .id = "gpio", .name = "Pins", .summary = "Pin control and readback",
    .cat = HB_CAT_TOOLS, .perms = HB_PERM_HW_GPIO, .icon = "gpio",
    .stop = stop, .view = view,
};

hb_result_t hb_app_gpio_register(void) { return hb_app_register(&APP); }
