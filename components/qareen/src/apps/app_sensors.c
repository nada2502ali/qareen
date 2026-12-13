#include "hb_apps.h"
#include "hb_fmt.h"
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
            char val[32], num[16];
            /* Q843: fixed-point, because the device links newlib's nano format and has no %f. Same shape on the glass. */
            hb_fmt_dec(num, sizeof num, v, 1);
            snprintf(val, sizeof(val), "%s %s", num, unit);
            hb_app_row(s_body, label, val, HB_C_TXT);
        } else if (r == HB_ERR_NO_HW) {
            // The probe found a chip this build has no driver for. Name the chip
            // and say so; "driver pending" told the user nothing they could act on.
            char why[40];
            snprintf(why, sizeof why, "no driver: %.24s", hb_hal_sensor_chip(i));
            hb_app_row(s_body, label, why, HB_C_WARN);
        } else {
            hb_app_row(s_body, label, "read failed", HB_C_DANGER);
        }
    }
}

static void refresh_cb(lv_event_t *e) { (void)e; refresh(); }

static lv_obj_t *view(lv_obj_t *parent)
{
    // Heights from the region (D93), the app_ble shape: the body takes what the
    // button bar leaves and scrolls inside it.
    // The bar is built first so its height is measured, not assumed: a bar sized
    // to a number is a number the body was then sized around.
    lv_obj_t *bar = hb_app_bar(parent);
    hb_button(bar, "READ NOW", HB_C_BLUE, refresh_cb, NULL);
    lv_obj_update_layout(bar);
    /* Q537: the bar's own rule, asked of every page that builds one. It ran on this page only while it was
     * called from one file, so a bar that did not fit shipped on every other page and no gate could see it. */
    hb_app_bar_check(bar);
    const int body_h = hb_app_body_for((int)lv_obj_get_height(bar));
    lv_obj_t *p = hb_app_panel(parent, "SENSORS", body_h);
    lv_obj_t *body = hb_app_body_h(p, body_h);
    lv_obj_set_flex_flow(body, LV_FLEX_FLOW_COLUMN);
    s_body = body;
    lv_obj_move_to_index(p, 0);
    refresh();
    hb_app_body_fit(body);
    return body;
}

static const hb_app_t APP = {
    .id = "sensors", .name = "Sensors", .summary = "I2C sensor inventory and readings",
    .cat = HB_CAT_LAB, .perms = 0, .icon = "sensors", .view = view,
};

void hb_app_sensors_register(void) { hb_app_register(&APP); }
