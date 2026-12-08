#include "hb_apps.h"
#include "hb_ui.h"
#include "hb_scope.h"
#include "hb_hal.h"
#include "hb_evidence.h"
#include "hb_log.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// The scope-token caveat, in the list rather than beside it: on a 170 px board it
// is nine lines and left no room for the rows or the buttons.
#define MISSION_NOTE \
    "Every offensive application refuses to start without a signed scope token. The " \
    "token names the target, the operator and an expiry, the device verifies it, and " \
    "each action it unlocks is written into the evidence case."

static lv_obj_t *s_body;
/* Q: SAVE NOTE is a button whose whole purpose is to add a record to the case, and it
 * reported the outcome to the log and nowhere else - the screen redrew identically whether
 * the record was written, already there, or refused. The last outcome is a row now. */
static char s_last[80];
static bool s_have_last;
static bool s_last_ok;

static void evidence_cb(lv_event_t *e);

static void render(void)
{
    if (!s_body) return;
    lv_obj_clean(s_body);
    /* The caveat goes last, on every panel. It used to be the first child, re-added on every rebuild, and
     * on a short panel the note ran to about five lines at that width: the first screen was the caveat and
     * not one fact, a warning that displaced everything it was warning about. Last, it still sits under the
     * rows it applies to and is still on the page, one scroll down. */
    const hb_scope_t *sc = hb_scope_current();
    char b[64];
    /* The evidence block comes first, because the first thing a person opens this screen for is whether the
     * record is intact and whether their authority is live. Every board used to show none of it without
     * scrolling: the whole block sat below the fold, three screens down on the smallest panel. */
    /* A row that does not fit its panel stacks its value under its name and becomes two or three lines
     * high, so on 170 px the record spent its whole height on three rows. The names shorten there, and the
     * verdict stays: Bound, Expiry, Out of scope, Case, Artifacts. */
    const bool narrow = lv_display_get_horizontal_resolution(lv_display_get_default()) < 240;
    /* The 170 px boards have the band, which says the radio state at the top of the page. Where the band is
     * dropped the record says it itself, as its own first row inside the scroll: a fixed line above the
     * record cost the smallest board a whole row, and the record is the point of that screen.
     * The label is "Record", not "Radio": "Radio  NONE / NONE" reads as a statement about the radio - that
     * there is no radio - when it is a count of what has been observed and confirmed. The label has to say
     * what the numbers are. */
    if (hb_ui_header_in_box()) hb_app_row(s_body, "Record", hb_ui_app_axes_values(), HB_C_TXT2);
    hb_app_row(s_body, "Bound", hb_scope_mode_str(), HB_C_TXT2);
    {
        char ex[48];
        hb_scope_expiry_value(ex, sizeof ex);
        if (narrow && !hb_scope_active()) snprintf(ex, sizeof ex, "none");
        hb_app_row(s_body, "Expiry", ex, HB_C_TXT2);
    }
    snprintf(b, sizeof(b), "%lu", (unsigned long)hb_scope_denied());
    hb_app_row(s_body, "Out of scope", b,
               hb_scope_denied() ? HB_C_WARN : HB_C_TXT2);
    /* Q267: the count the recon page's note promised, on the page that installs the scope - the one that
     * renders. hb_gate_refusals() had no reader on any surface: the sentence said "the refusal is counted"
     * and nothing showed the number. */
    snprintf(b, sizeof(b), "%lu", (unsigned long)hb_gate_refusals());
    hb_app_row(s_body, "Gate refusals", b, hb_gate_refusals() ? HB_C_WARN : HB_C_TXT2);
    hb_app_row(s_body, "Case", hb_evidence_case(), HB_C_TXT2);
    snprintf(b, sizeof(b), "%u", (unsigned)hb_evidence_count());
    hb_app_row(s_body, "Artifacts", b, HB_C_TXT2);
    /* Identity rows: what this engagement is, after the state of the record itself. */
    hb_app_row(s_body, "Assessment", hb_scope_active() ? sc->id : "none",
               hb_scope_active() ? HB_C_TXT : HB_C_DISABLED);
    hb_app_row(s_body, "Name", hb_scope_active() ? sc->name : "-", HB_C_TXT2);
    hb_app_row(s_body, "Target", hb_scope_active() ? sc->cidr : "-", HB_C_TXT2);
    // The token id is the row, not a yes/no: "confirmed" is a state a reader has
    // to take on trust, and the id is the thing the evidence records carry.
    hb_app_row(s_body, "Token", sc->token_installed ? sc->token_id : "none",
               hb_scope_confirmed() ? HB_C_OK : HB_C_WARN);
    hb_app_row(s_body, "Operator", sc->token_installed ? sc->operator_name : "-", HB_C_TXT2);
    /* Q213: this row was labelled "Expiry" and drew the mode string, so the answer to "when does my
     * authority end" was "session cap". Two rows now, because they are two facts: the bound is what
     * kind of limit it is (and whether the instant can be trusted), the expiry is the instant. */
    if (s_have_last) hb_app_row(s_body, "Last save", s_last, s_last_ok ? HB_C_OK : HB_C_WARN);
    hb_app_note(s_body, MISSION_NOTE, HB_C_TXT2);
}

static void new_scope_cb(lv_event_t *e)
{
    (void)e;
    hb_scope_begin("lab-assessment", "192.168.1.0/24", 120);
    render();
}

static void install_cb(lv_event_t *e)
{
    (void)e;
    // A token arrives by the file transfer page, which lands it in inbox/. The
    // tokens/ directory is the same thing for an operator who copied it onto the
    // card by hand, so both are tried and the second only if the first is absent.
    char path[96];
    snprintf(path, sizeof path, "%s/inbox/token.qrt", hb_hal_storage_root());
    hb_result_t r = hb_scope_install_token_file(path);
    if (r == HB_ERR_NO_HW) {
        snprintf(path, sizeof path, "%s/tokens/token.qrt", hb_hal_storage_root());
        r = hb_scope_install_token_file(path);
    }
    if (r != HB_OK) HB_LOGW("mission", "token refused: %s", hb_scope_last_refusal());
    render();
}

static bool s_confirm_end;

static void end_yes_cb(lv_event_t *e)
{
    (void)e;
    s_confirm_end = false;
    hb_scope_end();
    render();
}

static void end_no_cb(lv_event_t *e)
{
    (void)e;
    s_confirm_end = false;
    render();
}

/* END is the one irreversible action on this page: it closes the case. A symbol bar makes a wrong tap
 * cheap to make and impossible to undo, and no legend prevents a wrong tap - so END asks first, in the
 * bar, without costing a record row. */
static void end_cb(lv_event_t *e)
{
    (void)e;
    s_confirm_end = true;
    render();
}

static void evidence_cb(lv_event_t *e)
{
    (void)e;
    const char *note = "operator note: passive survey, no active testing performed\n";
    char sha[65];
    const hb_result_t r = hb_evidence_write("note-0001.txt", note, strlen(note), "mission", sha, sizeof(sha));
    HB_LOGI("mission", "evidence write: %s", hb_result_name(r));
    /* The note is a constant, so a second press produces the same bytes and the store answers
     * "already recorded". That is a success for the operator - the record for this note is in
     * the case - and it used to be indistinguishable from a refusal on this screen. */
    s_last_ok = (r == HB_OK || r == HB_ERR_ALREADY_RECORDED);
    snprintf(s_last, sizeof s_last, "%s", r == HB_ERR_ALREADY_RECORDED
             ? "already in the case" : hb_result_name(r));
    s_have_last = true;
    render();
}

static lv_obj_t *view(lv_obj_t *parent)
{
    // Heights from the region (D93). The note lives in the body, not beside it:
    // this paragraph is nine lines on a 170 px board and there is no room for it,
    // the rows and the bar at once. Inside the scroll it stays readable and the
    // buttons stay on the screen.
    lv_obj_t *bar = hb_app_bar(parent);
    /* Below 240 px the four actions are symbols, because four word labels need 171 px and the bar has
     * 126 there: + starts a scope, the keyboard installs a token, the stop square ends it, the floppy
     * saves the note. All four glyphs are in the bar's face - hb_font_has() is 1 for each of them at
     * runtime - and EDIT (U+F044) is the one LVGL symbol this face does not carry, so it is not used. */
    const bool narrow = lv_display_get_horizontal_resolution(lv_display_get_default()) < 240;
    /* HB_CONFIRM_END renders the confirmation without a tap, the way HB_FORCE_REFUSAL renders the refusal
     * pages: the state a destructive action puts the page in has to be a frame somebody looked at. */
    if (getenv("HB_CONFIRM_END")) s_confirm_end = true;
    if (s_confirm_end) {
        hb_button_sm(bar, "CONFIRM END", HB_C_WARN, end_yes_cb, NULL);
        hb_button_sm(bar, "CANCEL", HB_C_TXT2, end_no_cb, NULL);
    } else {
        hb_button_sm(bar, narrow ? LV_SYMBOL_PLUS : "NEW", HB_C_BLUE, new_scope_cb, NULL);
        hb_button_sm(bar, narrow ? LV_SYMBOL_KEYBOARD : "TOKEN", HB_C_WARN, install_cb, NULL);
        hb_button_sm(bar, narrow ? LV_SYMBOL_STOP : "END", HB_C_TXT2, end_cb, NULL);
        hb_button_sm(bar, narrow ? LV_SYMBOL_SAVE : "NOTE", HB_C_CYAN, evidence_cb, NULL);
    }
    lv_obj_update_layout(bar);
    hb_app_bar_check(bar);
    const int body_h = hb_app_body_for((int)lv_obj_get_height(bar));
    /* Compact when the panel cannot give the record three rows with the header and the gap in place: the
     * header and the gap go, the record stays. */
    const int compact = hb_app_body_compact();
    lv_obj_t *p = hb_app_panel(parent, compact ? NULL : "ASSESSMENT SCOPE", body_h);
    lv_obj_t *body = hb_app_body_h(p, body_h);
    /* No row gap: the body is sized in whole rows of 22, and a 2 px gap made three rows need 70 px in a
     * 66 px body, so the fit cut the row the arithmetic had just granted. */
    lv_obj_set_style_pad_row(body, 0, 0);
    s_body = body;
    lv_obj_move_to_index(p, 0);
    render();
    hb_app_body_fit(body);
    return body;
}

static const hb_app_t APP = {
    .id = "mission", .name = "Mission Center", .summary = "Assessment scope, confirmation, evidence",
    .cat = HB_CAT_OFFENSIVE, .perms = HB_PERM_STORAGE_W, .icon = "mission",
    // Creating a scope is the act that unlocks everything else, so this screen
    // carries the token install step and cannot require a token or a confirmation
    // of its own, or no token could ever be installed. It used to ask to be armed,
    // which was a second lock on the one door with the key behind it.
    .needs_confirm = false,
    .view = view,
};

void hb_app_mission_register(void) { hb_app_register(&APP); }
