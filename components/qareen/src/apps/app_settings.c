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
    /* The page counts what this device has granted out of what it can grant, and names the first thing missing.
     * It used to draw the grant mask as a hex literal, which is the system's own bitmask shown to the person holding
     * the device - the one thing UI-COPY-01's rule forbids - and it named a document section as the theme. */
    static const uint32_t all[] = { HB_PERM_STORAGE_R, HB_PERM_STORAGE_W, HB_PERM_NET_READ, HB_PERM_NET_CONFIG,
                                    HB_PERM_HW_RF, HB_PERM_HW_GPIO, HB_PERM_HW_IR, HB_PERM_HW_NFC,
                                    HB_PERM_SYS_ADMIN, HB_PERM_RF_TX };
    const uint32_t granted = hb_perm_granted();
    unsigned have = 0;
    const char *missing = NULL;
    for (size_t i = 0; i < sizeof all / sizeof all[0]; i++) {
        if (granted & all[i]) have++;
        else if (missing == NULL) missing = hb_perm_name(all[i]);
    }
    char b[24];
    snprintf(b, sizeof(b), "%u of %u", have, (unsigned)(sizeof all / sizeof all[0]));
    hb_app_row(s_body, "Permissions", b, HB_C_TXT);
    if (missing) hb_app_row(s_body, "Not granted", missing, HB_C_WARN);
    hb_app_row(s_body, "Applies to", "every app", HB_C_WARN);
    hb_app_row(s_body, "Motion", hb_config_get_i32("motion", 1) ? "full" : "reduced", HB_C_TXT2);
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
    // Heights from the region (D93). The bar is built first so its height is measured, not assumed.
    /* Q537: two f_sm buttons were 34 px wider than the bar on a 170 px panel, and the wrap hid it. The micro variant
     * leaves the full word 17 px over on that panel and fits it on the 240 px one, so the narrow board keeps the
     * short word the rest of the UI uses for the same move ('OPEN >' on the settings row). Measured, not typed:
     * check_bars.sh renders this page on every panel and refuses a bar that does not fit. */
    lv_obj_t *bar = hb_app_bar(parent);
    hb_button_sm(bar, "MOTION", HB_C_BLUE, motion_cb, NULL);
    const int dw = (int)lv_display_get_horizontal_resolution(lv_obj_get_display(parent));
    hb_button_sm(bar, dw < 220 ? "OPEN" : "ALL SETTINGS", HB_C_CYAN, open_cb, NULL);
    lv_obj_update_layout(bar);
    /* Q537: the bar's own rule, asked of every page that builds one. It ran on this page only while it was
     * called from one file, so a bar that did not fit shipped on every other page and no gate could see it. */
    hb_app_bar_check(bar);
    const int body_h = hb_app_body_for((int)lv_obj_get_height(bar));
    lv_obj_t *p = hb_app_panel(parent, "PREFERENCES", body_h);
    lv_obj_t *body = hb_app_body_h(p, body_h);
    lv_obj_set_flex_flow(body, LV_FLEX_FLOW_COLUMN);
    s_body = body;
    lv_obj_move_to_index(p, 0);
    refresh();
    hb_app_body_fit(body);
    return body;
}

static const hb_app_t APP = {
    .id = "settings", .name = "Settings", .summary = "Preferences, permissions, storage",
    .cat = HB_CAT_SYSTEM, .perms = 0, .icon = "settings", .view = view,
};

void hb_app_settings_register(void) { hb_app_register(&APP); }
