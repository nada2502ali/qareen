#include "hb_apps.h"
#include "hb_hal.h"

static lv_obj_t *view(lv_obj_t *parent)
{
    lv_obj_t *p = hb_app_panel(parent, "INFRARED", 120);
    lv_obj_t *body = lv_obj_create(p);
    lv_obj_remove_style_all(body);
    lv_obj_set_size(body, lv_pct(100), 84);
    lv_obj_align(body, LV_ALIGN_TOP_LEFT, 0, 20);
    lv_obj_set_flex_flow(body, LV_FLEX_FLOW_COLUMN);
    bool present = hb_hal_ir_present();
    hb_app_row(body, "Front end", present ? "detected" : "not present", present ? HB_C_OK : HB_C_WARN);
    hb_app_row(body, "Capture", "driver pending", HB_C_DISABLED);
    hb_app_row(body, "Transmit", "driver pending", HB_C_DISABLED);
    hb_app_note(parent, "The HAL answers honestly rather than inventing a remote or a capture. The RMT encoder "
                        "lands with the hardware bench test.", HB_C_TXT2);
    return p;
}

static const hb_app_t APP = {
    .id = "ir", .name = "IR Lab", .summary = "Infrared front end",
    .cat = HB_CAT_LAB, .perms = HB_PERM_HW_IR, .icon = "ir", .view = view,
};

void hb_app_ir_register(void) { hb_app_register(&APP); }
