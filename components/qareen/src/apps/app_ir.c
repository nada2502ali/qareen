#include "hb_apps.h"
#include "hb_hal.h"

static lv_obj_t *view(lv_obj_t *parent)
{
    // Heights from the region (D93). The note lives in the body: it is four lines
    // on a 170 px board, and beside the rows it pushed them under the fold.
    const int body_h = hb_app_body_for(0);
    lv_obj_t *p = hb_app_panel(parent, "INFRARED", body_h);
    lv_obj_t *body = hb_app_body_h(p, body_h);
    lv_obj_set_flex_flow(body, LV_FLEX_FLOW_COLUMN);
    bool present = hb_hal_ir_present();
    hb_app_row(body, "Front end", present ? "detected" : "not present", present ? HB_C_OK : HB_C_WARN);
    hb_app_row(body, "Capture", "driver pending", HB_C_DISABLED);
    hb_app_row(body, "Transmit", "driver pending", HB_C_DISABLED);
    hb_app_note(body, "The HAL answers honestly rather than inventing a remote or a capture. The RMT encoder "
                       "lands with the hardware bench test.", HB_C_TXT2);
    hb_app_body_fit(body);
    return p;
}

static const hb_app_t APP = {
    .id = "ir", .name = "IR Lab", .summary = "Infrared front end status; capture and transmit not implemented",
    .cat = HB_CAT_LAB, .perms = HB_PERM_HW_IR, .icon = "ir", .view = view,
};

void hb_app_ir_register(void) { hb_app_register(&APP); }
