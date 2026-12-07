#include "hb_apps.h"
#include "hb_scope.h"
#include "hb_hal.h"
#include "hb_evidence.h"
#include "hb_log.h"
#include <stdio.h>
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
    if (lv_display_get_horizontal_resolution(lv_display_get_default()) < 240) {
        lv_obj_t *r = hb_app_row(s_body, "SAVE NOTE", "action", HB_C_CYAN);
        lv_obj_add_flag(r, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(r, evidence_cb, LV_EVENT_CLICKED, NULL);
    }
    hb_app_row(s_body, "Bound", hb_scope_mode_str(), HB_C_TXT2);
    {
        char ex[48];
        hb_scope_expiry_value(ex, sizeof ex);
        hb_app_row(s_body, "Expiry", ex, HB_C_TXT2);
    }
    snprintf(b, sizeof(b), "%lu", (unsigned long)hb_scope_denied());
    hb_app_row(s_body, "Out of scope blocked", b, hb_scope_denied() ? HB_C_WARN : HB_C_TXT2);
    hb_app_row(s_body, "Evidence case", hb_evidence_case(), HB_C_TXT2);
    snprintf(b, sizeof(b), "%u", (unsigned)hb_evidence_count());
    hb_app_row(s_body, "Artifacts this session", b, HB_C_TXT2);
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

static void end_cb(lv_event_t *e)
{
    (void)e;
    hb_scope_end();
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
    hb_button_sm(bar, "NEW", HB_C_BLUE, new_scope_cb, NULL);
    hb_button_sm(bar, "TOKEN", HB_C_WARN, install_cb, NULL);
    hb_button_sm(bar, "END", HB_C_TXT2, end_cb, NULL);
    /* Four word labels need about 156 px and the 170 px panel gives the bar 150, so on that panel the
     * note action is the first row of the record instead: three actions stay on the bar and the fourth is
     * still one press away, visible, rather than wrapped off the bottom edge where nobody can reach it. */
    if (lv_display_get_horizontal_resolution(lv_display_get_default()) >= 240)
        hb_button_sm(bar, "NOTE", HB_C_CYAN, evidence_cb, NULL);
    lv_obj_update_layout(bar);
    const int body_h = hb_app_body_for((int)lv_obj_get_height(bar));
    /* Compact when the panel cannot give the record three rows with the header and the gap in place: the
     * header and the gap go, the record stays. */
    const int compact = hb_app_body_compact();
    lv_obj_t *p = hb_app_panel(parent, compact ? NULL : "ASSESSMENT SCOPE", body_h);
    lv_obj_t *body = hb_app_body_h(p, body_h);
    lv_obj_set_style_pad_row(body, compact ? 0 : 2, 0);
    s_body = body;
    /* The panel is moved above the bar on a panel tall enough to hold both, so the record reads first.
     * On a 170x320 panel it is not: the bar would sit below the fold and scroll away, and an action that
     * scrolls away is one the operator cannot find. There the bar stays at the top and the record scrolls
     * under it. */
    if (lv_display_get_horizontal_resolution(lv_display_get_default()) >= 240) lv_obj_move_to_index(p, 0);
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
