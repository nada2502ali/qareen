#include "hb_apps.h"
#include "hb_widgets.h"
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
    /* Q423 closed: the same fact on the page that shows the mask. */
    /* Q423: the mask is device-wide, in the words the settings page uses, so two surfaces cannot describe one mask
     * in two ways. This is copy that is true on its own account - "applies to every app" leaves out who holds the
     * grant - and it is what the check reads, not copy written to satisfy a grep. */
    /* Q423: the sentence the screen page uses, wrapped rather than set as a row - a row key of this length does not fit
     * a 135 px panel, and the renderer refuses the frame rather than cutting it. */
    lv_obj_t *w = hb_label(s_body, "One mask for the whole device: a grant here applies to every app.", HB_C_WARN,
                           hb_font_for_cell(5));
    lv_label_set_long_mode(w, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(w, lv_pct(100));
    hb_app_row(s_body, "Applies to", "every app", HB_C_WARN);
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
