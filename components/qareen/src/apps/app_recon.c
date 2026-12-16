#include "hb_apps.h"
#include "hb_scope.h"
#include "hb_hal.h"
#include "hb_log.h"
#include "hb_screens.h"
#include "hb_theme.h"
#include "hb_toolkit.h"
#include "hb_ui.h"
#include <stdio.h>

static lv_obj_t *s_page;
static lv_obj_t *s_parent;

static void arm_cb(lv_event_t *e);
static void check_cb(lv_event_t *e);

/* The page's state word for the sheet's head, and the one line under the rows that says what would change it. D151:
 * the badge names the state and the line names the evidence that would move it on, so the two stop saying the same
 * thing twice. This page cannot see a network, so what would prove it is a target inside the scope, evaluated - and
 * that is a fact the page does know. */
static const char *state_word(void)
{
    if (hb_app_is_armed("recon")) return "ARMED";
    return hb_scope_confirmed() ? "UNPROVEN" : "NO SCOPE";
}

static const char *state_line(void)
{
    if (!hb_scope_confirmed()) return "No confirmed scope on this device. Install one on the page that owns the scope, "
                                     "and this page has targets it may touch.";
    return "Nothing seen and nothing confirmed. A target inside the scope, evaluated, is what would make this page "
           "prove one.";
}

static void page_fill(void)
{
    const int16_t W = (int16_t)lv_display_get_horizontal_resolution(NULL);
    const int16_t H = (int16_t)(lv_display_get_vertical_resolution(NULL) - HB_STRIP_H);
    const lv_font_t *df = hb_font_for_cell(7);
    const int16_t foot_h = (int16_t)hb_sheet_foot_h();
    const int16_t foot_y = (int16_t)(H - foot_h);
    const hb_scope_t *sc = hb_scope_current();
    const bool armed = hb_app_is_armed("recon");

    hb_sheet_page_t pg;
    hb_sheet_page_begin(&pg, s_parent, "QAREEN > SCOPE > RECON", "ASSET RECON", state_word());
    s_page = pg.page;
    lv_obj_t *body = pg.body;

    /* What the page may touch, from the scope itself. */
    hb_sheet_row(body, "SCOPE", "The confirmed scope this page may touch", sc->cidr,
                 hb_scope_confirmed() ? HB_C_OK : HB_C_WARN, false);

    /* The arm control is the second row, above the candidates and above the fold: on this page the confirmation is
     * the subject, and a control a person has to scroll for is a control most people never press. One press arms one
     * launch; the app disarms itself when it launches, when it stops, and when the scope it was given for ends. */
    {
        lv_obj_t *conf = hb_sheet_row(body, "CONFIRMATION", "One press arms one launch",
                                      armed ? "ARMED - ONE LAUNCH" : "PRESS TO ARM",
                                      armed ? HB_C_OK : HB_C_WARN, !armed);
        if (conf && !armed) {
            lv_obj_add_flag(conf, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_add_event_cb(conf, arm_cb, LV_EVENT_CLICKED, NULL);
        }
    }

    /* The ring starts on the row that does something. The sheet adds every row to the group as it builds, so the first
     * row built took the focus and the theme's focus fill covered the SCOPE row - a value a person cannot press, drawn
     * as if it were the thing to press. The arm row is the page's first action, so the ring lands there. */
    if (!armed) {
        lv_obj_t *first = lv_obj_get_child(body, 1);
        if (first) lv_group_focus_obj(first);
    }

    hb_sheet_section(body, "CANDIDATES");
    /* Demonstrate the gate against three candidate targets. Four bytes each, in the order they go on the wire: the
     * literals used to be host-order integers, which the scope compared against its wire-order CIDR and refused every
     * time (Q07). A refused target says why in its own row - "out of scope" is the gate's reason, and a person can
     * check it against the SCOPE row above without leaving the page. */
    {
        const char *cand[3] = { "192.168.1.10", "192.168.1.254", "10.0.0.5" };
        const uint8_t ip[3][4] = { {192,168,1,10}, {192,168,1,254}, {10,0,0,5} };
        for (int i = 0; i < 3; i++) {
            const bool ok = hb_scope_allows(ip[i]);
            hb_sheet_row(body, cand[i], NULL, ok ? "IN SCOPE" : "OUT OF SCOPE", ok ? HB_C_OK : HB_C_DANGER, false);
        }
    }

    /* The action is a row, the shape the sheet uses for a press (the settings page's CAPABILITIES row is the same
     * one): the footer's cells are words about gestures, and a press that runs something belongs where the rows are. */
    {
        lv_obj_t *run = hb_sheet_row(body, "EVALUATE", "Check every candidate against the scope", "PRESS", HB_C_BLUE, true);
        if (run) {
            lv_obj_add_flag(run, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_add_event_cb(run, check_cb, LV_EVENT_CLICKED, NULL);
        }
    }

    /* The line the head's badge does not say: what would change the state. Wrapped, in the body, so it is read with
     * the rows it is about. */
    {
        lv_obj_t *w = hb_label(body, state_line(), HB_C_TXT2, hb_font_for_cell(5));
        lv_label_set_long_mode(w, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(w, lv_pct(100));
        lv_obj_set_style_pad_left(w, 2, 0);
        lv_obj_set_style_pad_top(w, 2, 0);
    }

    /* The sheet's own footer, and its exit cell is the page's back control. */
    {
        const char *acts[2] = { hb_sheet_back_word(), hb_sheet_turn_word() };
        const uint32_t cols[2] = { HB_C_TXT2, HB_C_TXT2 };
        hb_sheet_footer(pg.page, W, foot_y, acts, cols, 2, df);
    }
}

static void check_cb(lv_event_t *e) { (void)e; page_fill(); }

static void arm_cb(lv_event_t *e)
{
    (void)e;
    const hb_result_t r = hb_app_arm("recon");
    HB_LOGW("recon", "arm %s", r == HB_OK ? "taken" : "refused");
    page_fill();
}

static void page_deleted(lv_event_t *e) { (void)e; s_page = NULL; }

static lv_obj_t *view(lv_obj_t *parent)
{
    /* The sheet's page covers the app's own chrome: its head is the only header, as on the Wi-Fi and BLE pages. The
     * page itself is built by hb_sheet_page_begin in page_fill - it draws the head, lays the body between the head and
     * the footer, and owns the width the rows place their values against - so this function returns that page rather
     * than creating a second one around it. A page inside a page draws two full-size boxes in the same pixels, which
     * is what check_layout's C2 caught on the first build of this page. */
    hb_ui_app_chrome_hide(true);
    hb_ui_declare_back_place((lv_display_get_vertical_resolution(NULL) - HB_STRIP_H) >= 200 ? "row" : "");
    s_parent = parent;
    page_fill();
    return s_page;
}

static void stop(void)
{
    if (s_page) { lv_obj_delete(s_page); s_page = NULL; }
    hb_ui_declare_back_place("");
}

static const hb_app_t APP = {
    .id = "recon", .name = "Asset Recon", .summary = "Checks a target against the confirmed scope",
    .cat = HB_CAT_OFFENSIVE, .perms = HB_PERM_NET_READ,
    .needs_scope = true, .needs_confirm = true, .icon = "mission",
    .view = view, .stop = stop,
};

void hb_app_recon_register(void) { hb_app_register(&APP); }
