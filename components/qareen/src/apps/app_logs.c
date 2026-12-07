#include "hb_apps.h"
#include "hb_log.h"
#include <stdio.h>

static lv_obj_t *s_body;

static void refresh(void)
{
    if (!s_body) return;
    lv_obj_clean(s_body);
    for (size_t i = 0; i < 9; i++) {
        hb_log_entry_t e;
        if (!hb_log_get(i, &e)) break;
        char right[80];
        snprintf(right, sizeof(right), "%.10s %.60s", e.tag, e.msg);
        uint32_t col = e.lvl == HB_LOG_ERROR ? HB_C_DANGER : e.lvl == HB_LOG_WARN ? HB_C_WARN : HB_C_TXT2;
        hb_app_row(s_body, right, "", col);
    }
    char b[64];
    snprintf(b, sizeof(b), "persist: %s   dropped: %lu",
             hb_log_persisting() ? "on" : "off", (unsigned long)hb_log_dropped());
    hb_app_note(s_body, b, HB_C_TXT2);
}

static void toggle_cb(lv_event_t *e)
{
    (void)e;
    hb_log_set_persist(!hb_log_persisting());
    refresh();
}

static void clear_cb(lv_event_t *e) { (void)e; hb_log_clear(); refresh(); }

static lv_obj_t *view(lv_obj_t *parent)
{
    // Heights from the region (D93), the app_ble shape: the body takes what the
    // bar leaves and scrolls, instead of a number measured on one board.
    const int region = hb_app_region_h();
    const int bar_h = 44;
    int body_h = region - bar_h - 16;
    const int lh = hb_fonts()->f_xs->line_height;
    if (body_h < 3 * lh) body_h = 3 * lh;
    // Whole lines only: a body ending mid-line shows half of the row below it.
    body_h = (body_h / lh) * lh;
    lv_obj_t *p = hb_app_panel(parent, "SYSTEM LOG", body_h);
    lv_obj_t *body = hb_app_body_h(p, body_h);
    lv_obj_set_flex_flow(body, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(body, 1, 0);
    s_body = body;
    lv_obj_t *bar = hb_app_panel(parent, NULL, bar_h);
    lv_obj_set_flex_flow(bar, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(bar, 8, 0);
    hb_button(bar, "PERSIST", HB_C_BLUE, toggle_cb, NULL);
    hb_button(bar, "CLEAR", HB_C_TXT2, clear_cb, NULL);
    refresh();
    hb_app_body_fit(body);
    return body;
}

static const hb_app_t APP = {
    .id = "logs", .name = "Logs", .summary = "Bounded system log with persistence",
    .cat = HB_CAT_HARDENING, .perms = HB_PERM_STORAGE_R, .icon = "logs", .view = view,
};

void hb_app_logs_register(void) { hb_app_register(&APP); }
