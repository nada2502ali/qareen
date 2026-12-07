#include "hb_apps.h"
#include "hb_hal.h"
#include <stdio.h>

static lv_obj_t *s_body;

static void refresh(void)
{
    if (!s_body) return;
    lv_obj_clean(s_body);
    size_t n = hb_hal_sensor_count();
    if (!n) {
        hb_app_note(s_body, "No sensor detected on the bus.", HB_C_WARN);
        return;
    }
    for (size_t i = 0; i < n; i++) {
        char label[24] = "", unit[8] = "";
        float v = 0;
        hb_result_t r = hb_hal_sensor_read(i, label, sizeof(label), &v, unit, sizeof(unit));
        if (r == HB_OK) {
            char val[32];
            snprintf(val, sizeof(val), "%.1f %s", (double)v, unit);
            hb_app_row(s_body, label, val, HB_C_TXT);
        } else if (r == HB_ERR_NO_HW) {
            // The probe found a chip this build has no driver for. Name the chip
            // and say so; "driver pending" told the user nothing they could act on.
            char why[40];
            snprintf(why, sizeof why, "no driver: %s", hb_hal_sensor_chip(i));
            hb_app_row(s_body, label, why, HB_C_WARN);
        } else {
            hb_app_row(s_body, label, "read failed", HB_C_DANGER);
        }
    }
}

static void refresh_cb(lv_event_t *e) { (void)e; refresh(); }

static lv_obj_t *view(lv_obj_t *parent)
{
    lv_obj_t *p = hb_app_panel(parent, "SENSORS", 200);
    lv_obj_t *body = lv_obj_create(p);
    lv_obj_remove_style_all(body);
    lv_obj_set_size(body, lv_pct(100), 160);
    lv_obj_align(body, LV_ALIGN_TOP_LEFT, 0, 20);
    lv_obj_set_flex_flow(body, LV_FLEX_FLOW_COLUMN);
    s_body = body;
    lv_obj_t *bar = hb_app_panel(parent, NULL, 44);
    lv_obj_set_flex_flow(bar, LV_FLEX_FLOW_ROW);
    hb_button(bar, "READ NOW", HB_C_BLUE, refresh_cb, NULL);
    refresh();
    return body;
}

static const hb_app_t APP = {
    .id = "sensors", .name = "Sensors", .summary = "I2C sensor inventory and readings",
    .cat = HB_CAT_LAB, .perms = 0, .icon = "sensors", .view = view,
};

void hb_app_sensors_register(void) { hb_app_register(&APP); }
