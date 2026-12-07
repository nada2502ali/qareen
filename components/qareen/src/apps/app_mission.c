#include "hb_apps.h"
#include "hb_scope.h"
#include "hb_hal.h"
#include "hb_evidence.h"
#include "hb_log.h"
#include <stdio.h>
#include <string.h>

static lv_obj_t *s_body;

static void render(void)
{
    if (!s_body) return;
    lv_obj_clean(s_body);
    const hb_scope_t *sc = hb_scope_current();
    char b[64];
    hb_app_row(s_body, "Assessment", hb_scope_active() ? sc->id : "none",
               hb_scope_active() ? HB_C_TXT : HB_C_DISABLED);
    hb_app_row(s_body, "Name", hb_scope_active() ? sc->name : "-", HB_C_TXT2);
    hb_app_row(s_body, "Target", hb_scope_active() ? sc->cidr : "-", HB_C_TXT2);
    // The token id is the row, not a yes/no: "confirmed" is a state a reader has
    // to take on trust, and the id is the thing the evidence records carry.
    hb_app_row(s_body, "Token", sc->token_installed ? sc->token_id : "none",
               hb_scope_confirmed() ? HB_C_OK : HB_C_WARN);
    hb_app_row(s_body, "Operator", sc->token_installed ? sc->operator_name : "-", HB_C_TXT2);
    // Two expiry modes, two names. A reader must be able to tell a token bounded
    // by a wall window from one bounded by a session cap without reading a manual.
    hb_app_row(s_body, "Expiry", hb_scope_mode_str(), HB_C_TXT2);
    snprintf(b, sizeof(b), "%lu", (unsigned long)hb_scope_denied());
    hb_app_row(s_body, "Out of scope blocked", b, hb_scope_denied() ? HB_C_WARN : HB_C_TXT2);
    hb_app_row(s_body, "Evidence case", hb_evidence_case(), HB_C_TXT2);
    snprintf(b, sizeof(b), "%u", (unsigned)hb_evidence_count());
    hb_app_row(s_body, "Artifacts this session", b, HB_C_TXT2);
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
    hb_result_t r = hb_evidence_write("note-0001.txt", note, strlen(note), "mission", sha, sizeof(sha));
    HB_LOGI("mission", "evidence write -> %d", (int)r);
    render();
}

static lv_obj_t *view(lv_obj_t *parent)
{
    lv_obj_t *p = hb_app_panel(parent, "ASSESSMENT SCOPE", 220);
    lv_obj_t *body = lv_obj_create(p);
    lv_obj_remove_style_all(body);
    lv_obj_set_size(body, lv_pct(100), 180);
    lv_obj_align(body, LV_ALIGN_TOP_LEFT, 0, 20);
    lv_obj_set_flex_flow(body, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(body, 2, 0);
    s_body = body;

    hb_app_note(parent, "Every offensive application refuses to start without a signed scope token. The "
                        "token names the target, the operator and an expiry, the device verifies it, and "
                        "each action it unlocks is written into the evidence case.", HB_C_TXT2);

    lv_obj_t *bar = hb_app_panel(parent, NULL, 44);
    lv_obj_set_flex_flow(bar, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(bar, 8, 0);
    hb_button(bar, "NEW", HB_C_BLUE, new_scope_cb, NULL);
    hb_button(bar, "TOKEN", HB_C_WARN, install_cb, NULL);
    hb_button(bar, "END", HB_C_TXT2, end_cb, NULL);
    hb_button(bar, "SAVE NOTE", HB_C_CYAN, evidence_cb, NULL);
    render();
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
