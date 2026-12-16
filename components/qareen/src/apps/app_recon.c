#include "hb_apps.h"
#include "hb_scope.h"
#include "hb_hal.h"
#include "hb_log.h"
#include <stdio.h>

static lv_obj_t *s_body;

static void arm_cb(lv_event_t *e);

static void render(void)
{
    if (!s_body) return;
    lv_obj_clean(s_body);
    const hb_scope_t *sc = hb_scope_current();
    hb_app_row(s_body, "Scope", sc->cidr, hb_scope_confirmed() ? HB_C_OK : HB_C_WARN);
    /* The arm control is this row, not a button on the bar: the bar carries the page's back control and the check that
     * holds every page to one back control went red on cardputer the moment a second button appeared there. A row that
     * can be pressed is the shape the rest of the tree uses for a page action, and it keeps the bar as it was.
     *
     * hb_app_launch() has refused an unarmed app since the confirmation step was written, and nothing called
     * hb_app_arm() - so the confirmation the product promises in its own words was prose and this page could not be
     * launched at all. One press gives the confirmation for one launch; the app disarms itself when it launches, when it
     * stops, and when the scope it was given for ends.
     *
     * The row sits above the candidates, not below them. On a 320x240 board the page holds six rows, four fit, and the
     * arm control was the fifth - so on the page whose whole subject is the confirmation step, the control that does the
     * confirming was below the fold and reachable only by scrolling with a rotary knob. Measured at 538ba66: rows max 4,
     * drawn 3, total 6, the Confirmation row drawn with v:0. */
    lv_obj_t *conf = hb_app_row(s_body, "Confirmation", hb_app_is_armed("recon") ? "ARMED - ONE LAUNCH" : "PRESS TO ARM",
                                hb_app_is_armed("recon") ? HB_C_OK : HB_C_WARN);
    if (conf) {
        lv_obj_add_flag(conf, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(conf, arm_cb, LV_EVENT_CLICKED, NULL);
    }
    // demonstrate the gate against three candidate targets
    const char *cand[3] = { "192.168.1.10", "192.168.1.254", "10.0.0.5" };
    // Four bytes each, in the order they go on the wire. The literals used to be
    // host-order integers, which the scope compared against its wire-order CIDR
    // and refused every time (Q07).
    const uint8_t ip[3][4] = { {192,168,1,10}, {192,168,1,254}, {10,0,0,5} };
    for (int i = 0; i < 3; i++) {
        bool ok = hb_scope_allows(ip[i]);
        /* The row says why, in the row. "refused" is a verdict with no reason in it: a person reading two red
         * words cannot tell an address outside the scope from one that was never tried or could not be reached,
         * and the answer was only ever in the log. The gate refuses on the scope and nothing else, so the word
         * the row carries is the scope's own. */
        hb_app_row(s_body, cand[i], ok ? "in scope" : "out of scope", ok ? HB_C_OK : HB_C_DANGER);
    }
    hb_app_note(s_body, "Active enumeration is phase 2. What exists today is the gate: a target outside the "
                        "confirmed scope is refused before any socket is opened, and the refusal is counted in "
                        "Mission Center, on the page that installs the scope.", HB_C_TXT2);
}

static void check_cb(lv_event_t *e) { (void)e; render(); }

static void arm_cb(lv_event_t *e)
{
    (void)e;
    const hb_result_t r = hb_app_arm("recon");
    HB_LOGW("recon", "arm %s", r == HB_OK ? "taken" : "refused");
    render();
}

static lv_obj_t *view(lv_obj_t *parent)
{
    // Heights from the region (D93), the app_ble shape: the body takes what the
    // button bar leaves and scrolls inside it.
    // The bar is built first so its height is measured, not assumed: a bar sized
    // to a number is a number the body was then sized around.
    lv_obj_t *bar = hb_app_bar(parent);
    hb_button(bar, "EVALUATE", HB_C_BLUE, check_cb, NULL);
    lv_obj_update_layout(bar);
    /* Q537: the bar's own rule, asked of every page that builds one. It ran on this page only while it was
     * called from one file, so a bar that did not fit shipped on every other page and no gate could see it. */
    hb_app_bar_check(bar);
    const int body_h = hb_app_body_for((int)lv_obj_get_height(bar));
    lv_obj_t *p = hb_app_panel(parent, "SCOPE GATE", body_h);
    lv_obj_t *body = hb_app_body_h(p, body_h);
    lv_obj_set_flex_flow(body, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(body, 2, 0);
    s_body = body;
    lv_obj_move_to_index(p, 0);
    render();
    hb_app_body_fit(body);
    return body;
}

static const hb_app_t APP = {
    .id = "recon", .name = "Asset Recon", .summary = "Checks a target against the confirmed scope",
    .cat = HB_CAT_OFFENSIVE, .perms = HB_PERM_NET_READ,
    .needs_scope = true, .needs_confirm = true, .icon = "mission",
    .view = view,
};

void hb_app_recon_register(void) { hb_app_register(&APP); }
