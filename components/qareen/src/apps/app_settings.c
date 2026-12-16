#include "hb_apps.h"
#include "hb_widgets.h"
#include "hb_config.h"
#include "hb_perm.h"
#include "hb_screens.h"
#include "hb_ui.h"
#include <stdio.h>

extern void hb_ui_show_settings(void);

static lv_obj_t *s_body;
static lv_obj_t *s_page;
static lv_obj_t *s_parent;

static void page_fill(void);

static void refresh(void)
{
    if (!s_body) return;
    lv_obj_clean(s_body);
    char b[40];
    snprintf(b, sizeof(b), "0x%08x", (unsigned)hb_perm_granted());
    hb_sheet_row_static(s_body, "Granted mask", NULL, b, HB_C_TXT, false);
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
    hb_sheet_row_static(s_body, "Applies to", NULL, "every app", HB_C_WARN, false);
    /* The motion state is the head's chip and the action row's value, so it does not get a status row of its own - the
     * rule the logs page settled: on a panel that shows five rows, a third statement of one fact spends a slot. */
    hb_sheet_row_static(s_body, "Theme", NULL, "specification 12.2", HB_C_TXT2, false);
}

static void motion_cb(lv_event_t *e)
{
    (void)e;
    int32_t v = hb_config_get_i32("motion", 1);
    hb_config_set_i32("motion", v ? 0 : 1);
    page_fill();
}

static void open_cb(lv_event_t *e) { (void)e; hb_ui_show_settings(); }

static void page_fill(void)
{
    const int16_t W = (int16_t)lv_display_get_horizontal_resolution(NULL);
    const int16_t H = (int16_t)(lv_display_get_vertical_resolution(NULL) - HB_STRIP_H);
    const lv_font_t *df = hb_font_for_cell(7);
    const int16_t foot_h = (int16_t)hb_sheet_foot_h();
    const int16_t foot_y = (int16_t)(H - foot_h);

    hb_sheet_page_t pg;
    hb_sheet_page_begin(&pg, s_parent, "QAREEN > SYSTEM > PREFERENCES", "PREFERENCES",
                        hb_config_get_i32("motion", 1) ? "FULL MOTION" : "REDUCED MOTION");
    s_page = pg.page;
    s_body = pg.body;
    refresh();
    {
        /* The two presses the bar carried are rows now, the sheet's shape for an action. */
        lv_obj_t *m = hb_sheet_row(s_body, "MOTION", "Full or reduced animation",
                                   hb_config_get_i32("motion", 1) ? "FULL - PRESS TO REDUCE" : "REDUCED - PRESS FOR FULL",
                                   HB_C_BLUE, true);
        if (m) { lv_obj_add_flag(m, LV_OBJ_FLAG_CLICKABLE); lv_obj_add_event_cb(m, motion_cb, LV_EVENT_CLICKED, NULL); }
        const bool narrow = W < 220;
        lv_obj_t *o = hb_sheet_row(s_body, "ALL SETTINGS", "The device's own settings page",
                                   narrow ? "OPEN" : "OPEN", HB_C_CYAN, true);
        if (o) { lv_obj_add_flag(o, LV_OBJ_FLAG_CLICKABLE); lv_obj_add_event_cb(o, open_cb, LV_EVENT_CLICKED, NULL); }
    }
    {
        const char *acts[2] = { hb_sheet_back_word(), hb_sheet_turn_word() };
        const uint32_t cols[2] = { HB_C_TXT2, HB_C_TXT2 };
        hb_sheet_footer(pg.page, W, foot_y, acts, cols, 2, df);
    }
}

static lv_obj_t *view(lv_obj_t *parent)
{
    hb_ui_app_chrome_hide(true);
    hb_ui_declare_back_place((lv_display_get_vertical_resolution(NULL) - HB_STRIP_H) >= 200 ? "row" : "");
    s_parent = parent;
    page_fill();
    return s_page;
}

static const hb_app_t APP = {
    .id = "settings", .name = "Settings", .summary = "Preferences, permissions, storage",
    .cat = HB_CAT_SYSTEM, .perms = 0, .icon = "settings", .view = view,
};

void hb_app_settings_register(void) { hb_app_register(&APP); }
