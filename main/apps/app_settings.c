#include "hb_apps.h"
#include "hb_config.h"
#include "hb_perm.h"
#include <stdio.h>

extern void hb_ui_show_settings(void);

static lv_obj_t *s_body;

static void refresh(void)
{
    if (!s_body) return;
    lv_obj_clean(s_body);
    char b[40];
    snprintf(b, sizeof(b), "0x%08x", (unsigned)hb_perm_granted());
    hb_app_row(s_body, "Granted mask", b, HB_C_TXT);
    hb_app_row(s_body, "Motion", hb_config_get_i32("motion", 1) ? "full" : "reduced", HB_C_TXT2);
    hb_app_row(s_body, "Theme", "specification 12.2", HB_C_TXT2);
}

static void motion_cb(lv_event_t *e)
{
    (void)e;
    int32_t v = hb_config_get_i32("motion", 1);
    hb_config_set_i32("motion", v ? 0 : 1);
    refresh();
}

static void open_cb(lv_event_t *e) { (void)e; hb_ui_show_settings(); }

static lv_obj_t *view(lv_obj_t *parent)
{
    lv_obj_t *p = hb_app_panel(parent, "PREFERENCES", 150);
    lv_obj_t *body = lv_obj_create(p);
    lv_obj_remove_style_all(body);
    lv_obj_set_size(body, lv_pct(100), 110);
    lv_obj_align(body, LV_ALIGN_TOP_LEFT, 0, 20);
    lv_obj_set_flex_flow(body, LV_FLEX_FLOW_COLUMN);
    s_body = body;
    lv_obj_t *bar = hb_app_panel(parent, NULL, 44);
    lv_obj_set_flex_flow(bar, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(bar, 8, 0);
    hb_button(bar, "MOTION", HB_C_BLUE, motion_cb, NULL);
    hb_button(bar, "ALL SETTINGS", HB_C_CYAN, open_cb, NULL);
    refresh();
    return body;
}

static const hb_app_t APP = {
    .id = "settings", .name = "Settings", .summary = "Preferences, permissions, storage",
    .cat = HB_CAT_SYSTEM, .perms = 0, .icon = "settings", .view = view,
};

void hb_app_settings_register(void) { hb_app_register(&APP); }
