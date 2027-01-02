#include "hb_apps.h"
#include "hb_log.h"
#include "hb_widgets.h"
#include "hb_config.h"
#include "hb_perm.h"
#include "hb_screens.h"
#include "hb_ui.h"
#include <stdio.h>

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
    /* 2026-12-18: the owner kept the row and gave it a value instead of a document reference. "specification 12.2"
     * was a note to us - a section of the design document - and it read as a theme name to the person holding
     * the device. The theme is monochrome at 12.2, which is what the row now says (docs/DECISIONS.md, 2026-12-11,
     * kept the row only if it had a real value; this is that value). */
    hb_sheet_row_static(s_body, "Theme", NULL, "monochrome, 12.2", HB_C_TXT2, false);
}

static void motion_cb(lv_event_t *e)
{
    (void)e;
    const int32_t v = hb_config_get_i32("motion", 1);
    /* Audit item 10: the row showed the new value whatever the store did. The write is proven now, so a store that
     * refuses it leaves the row reading the value the store actually holds. */
    if (hb_config_set_i32_proven("motion", v ? 0 : 1) != HB_OK)
        HB_LOGW("settings", "the motion row did not reach the store: it stays %s", v ? "on" : "off");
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
    /* 2026-12-18: the owner's copy decision. The page is the device's settings, and the header says so; "PREFERENCES"
     * named a category of the app's own making and left the two words the page is reached by ("settings") off the
     * screen that carries them. The action row below was already "ALL SETTINGS"; the header was the half that disagreed
     * with it. */
    /* The head's chip and its title share one line's width, and "DEVICE SETTINGS" is 92 px at the title face: with
     * "FULL MOTION" (51 px) beside it the title's box is 80 px on a 170 px panel, so the title wrapped to a second
     * line and the box cut it - the frame read "DEVICE" and stopped. The chip is a state, not a name, and the MOTION
     * row below spells the state out in full; on a narrow panel it keeps the word and gives up the noun. Measured on
     * t-embed-cc1101: box 113 px for a 92 px title. */
    const bool narrow = W < 220;
    const bool motion = hb_config_get_i32("motion", 1) != 0;
    const char *pos = motion ? (narrow ? "FULL" : "FULL MOTION") : (narrow ? "REDUCED" : "REDUCED MOTION");
    hb_sheet_page_begin(&pg, s_parent, "QAREEN > SYSTEM > DEVICE SETTINGS", "DEVICE SETTINGS", pos);
    s_page = pg.page;
    s_body = pg.body;
    refresh();
    {
        /* The two presses the bar carried are rows now, the sheet's shape for an action. */
        lv_obj_t *m = hb_sheet_row(s_body, "MOTION", "Full or reduced animation",
                                   hb_config_get_i32("motion", 1) ? "FULL - PRESS TO REDUCE" : "REDUCED - PRESS FOR FULL",
                                   HB_C_BLUE, true);
        if (m) { lv_obj_add_flag(m, LV_OBJ_FLAG_CLICKABLE); lv_obj_add_event_cb(m, motion_cb, LV_EVENT_CLICKED, NULL); }
        lv_obj_t *o = hb_sheet_row(s_body, "ALL SETTINGS", "The device's own settings page",
                                   narrow ? "OPEN" : "OPEN", HB_C_CYAN, true);
        if (o) { lv_obj_add_flag(o, LV_OBJ_FLAG_CLICKABLE); lv_obj_add_event_cb(o, open_cb, LV_EVENT_CLICKED, NULL); }
    }
    {
        const char *acts[2] = { hb_sheet_back_word(), hb_sheet_turn_word() };
        const uint32_t cols[2] = { HB_C_TXT2, HB_C_TXT2 };
        hb_sheet_footer_back(pg.page, W, foot_y, acts, cols, 2, df);
    }
}

static lv_obj_t *view(lv_obj_t *parent)
{
    hb_ui_app_chrome_hide(true);
    hb_ui_declare_back_place("footer");
    s_parent = parent;
    page_fill();
    return s_page;
}

static const hb_app_t APP = {
    .id = "settings", .name = "Settings", .summary = "Preferences, permissions, storage",
    .cat = HB_CAT_SYSTEM, .perms = 0, .icon = "settings", .view = view,
};

hb_result_t hb_app_settings_register(void) { return hb_app_register(&APP); }
