#include "hb_apps.h"
#include "hb_hal.h"
#include <stdio.h>

static lv_obj_t *view(lv_obj_t *parent)
{
    // Heights from the region (D93). No button bar on this page, so the body takes
    // the region and the note is its last row rather than a block below it.
    char st[40] = "no module";
    bool present = hb_hal_subghz_present();
    hb_hal_subghz_status(st, sizeof(st));

    const int body_h = hb_app_body_for(0);
    lv_obj_t *p = hb_app_panel(parent, "SUB-GHZ FRONT END", body_h);
    lv_obj_t *body = hb_app_body_h(p, body_h);
    lv_obj_set_flex_flow(body, LV_FLEX_FLOW_COLUMN);
    hb_app_row(body, "Module", present ? "detected" : "not present", present ? HB_C_OK : HB_C_WARN);
    hb_app_row(body, "Status", st, HB_C_TXT);
    hb_app_note(body, "No transmitter path: nothing emits on the sub-GHz band, so it cannot jam or "
                      "interfere. Capture lands in phase 2 behind the same boundary.", HB_C_TXT2);
    hb_app_body_fit(body);
    return p;
}

static const hb_app_t APP = {
    .id = "subghz", .name = "Sub-GHz Lab", .summary = "CC1101 module status; no receive path in this build",
    .cat = HB_CAT_LAB, .perms = HB_PERM_HW_RF, .icon = "rf", .view = view,
};

void hb_app_subghz_register(void) { hb_app_register(&APP); }
