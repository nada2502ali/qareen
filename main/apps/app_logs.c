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
    lv_obj_t *p = hb_app_panel(parent, "SYSTEM LOG", 250);
    lv_obj_t *body = lv_obj_create(p);
    lv_obj_remove_style_all(body);
    lv_obj_set_size(body, lv_pct(100), 210);
    lv_obj_align(body, LV_ALIGN_TOP_LEFT, 0, 20);
    lv_obj_set_flex_flow(body, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(body, 1, 0);
    s_body = body;
    lv_obj_t *bar = hb_app_panel(parent, NULL, 44);
    lv_obj_set_flex_flow(bar, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(bar, 8, 0);
    hb_button(bar, "PERSIST", HB_C_BLUE, toggle_cb, NULL);
    hb_button(bar, "CLEAR", HB_C_TXT2, clear_cb, NULL);
    refresh();
    return body;
}

static const hb_app_t APP = {
    .id = "logs", .name = "Logs", .summary = "Bounded system log with persistence",
    .cat = HB_CAT_HARDENING, .perms = HB_PERM_STORAGE_R, .icon = "logs", .view = view,
};

void hb_app_logs_register(void) { hb_app_register(&APP); }
