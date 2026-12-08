#include "hb_apps.h"
#include "hb_hal.h"
#include <stdio.h>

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
    /* The module declaration, drawn so the gate contract is readable on the
     * device: permission, scope, target kind and recorded effect. A transmit
     * module that cannot state these four is refused before hardware. */
    const hb_ir_declaration_t *d = hb_ir_declaration();
    char b[64];
    snprintf(b, sizeof b, "%s, scope %s", d->target_kind, d->needs_scope ? "required" : "not required");
    hb_app_row(body, "Declaration", b, HB_C_TXT2);
    snprintf(b, sizeof b, "perm HW_IR, records %s", d->recorded_effect);
    hb_app_row(body, "Gate", b, HB_C_TXT2);
    hb_ir_detector_t det;
    hb_hal_ir_detector_snapshot(&det);
    snprintf(b, sizeof b, "%lu decoded, %lu rejected",
             (unsigned long)det.frames, (unsigned long)det.rejected);
    hb_app_row(body, "Detector", b, det.frames ? HB_C_OK : HB_C_DISABLED);
    if (det.frames) {
        char desc[48];
        hb_ir_target_describe(&det.last, desc, sizeof desc);
        hb_app_row(body, "Last decoded", desc, HB_C_TXT);
    }
    hb_app_row(body, "Transmit", present ? "gated" : "no front end", HB_C_DISABLED);
    hb_app_note(body, "NEC encode/decode and the gated transmit path are built and host-tested. "
                       "No board profile names an IR pin yet, so nothing is emitted and the "
                       "claim stays stub until a front end is proven on hardware.", HB_C_TXT2);
    hb_app_body_fit(body);
    return p;
}

static const hb_app_t APP = {
    .id = "ir", .name = "IR Lab", .summary = "Infrared front end",
    .cat = HB_CAT_LAB, .perms = HB_PERM_HW_IR, .icon = "ir", .view = view,
};

void hb_app_ir_register(void) { hb_app_register(&APP); }
