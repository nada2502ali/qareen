#include "hb_apps.h"
#include "hb_hal.h"
#include <stdio.h>

static lv_obj_t *view(lv_obj_t *parent)
{
    char st[40] = "no module";
    bool present = hb_hal_subghz_present();
    hb_hal_subghz_status(st, sizeof(st));

    lv_obj_t *p = hb_app_panel(parent, "SUB-GHZ FRONT END", 130);
    lv_obj_t *body = lv_obj_create(p);
    lv_obj_remove_style_all(body);
    /* Three rows of the row height, measured from the rows themselves: the 94
     * was a guess that pushed the note under the fold on the 240 px panel. */
    lv_obj_set_size(body, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_align(body, LV_ALIGN_TOP_LEFT, 0, 20);
    lv_obj_set_flex_flow(body, LV_FLEX_FLOW_COLUMN);
    hb_app_row(body, "Module", present ? "detected" : "not present", present ? HB_C_OK : HB_C_WARN);
    hb_app_row(body, "Status", st, HB_C_TXT);

    hb_app_note(parent, "No transmitter path: nothing emits on the sub-GHz band, so it cannot jam or "
                        "interfere. Capture lands in phase 2 behind the same boundary.",
                HB_C_TXT2);
    return p;
}

static const hb_app_t APP = {
    .id = "subghz", .name = "Sub-GHz Lab", .summary = "CC1101 receive path and module status",
    .cat = HB_CAT_LAB, .perms = HB_PERM_HW_RF, .icon = "rf", .view = view,
};

void hb_app_subghz_register(void) { hb_app_register(&APP); }
