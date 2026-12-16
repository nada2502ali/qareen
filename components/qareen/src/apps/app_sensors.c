#include "hb_apps.h"
#include "hb_fmt.h"
#include "hb_hal.h"
#include "hb_screens.h"
#include "hb_ui.h"
#include <stdio.h>

static lv_obj_t *s_page;
static lv_obj_t *s_parent;
static lv_obj_t *s_body;

/* The head's word: how many sensors the bus answered with. A page whose subject is an inventory says how long it is. */
static void head_word(char *b, size_t n)
{
    const size_t c = hb_hal_sensor_count();
    if (!c) snprintf(b, n, "NO SENSOR");
    else snprintf(b, n, "%u SENSOR%s", (unsigned)c, c == 1 ? "" : "S");
}

static void refresh(void);
static void page_fill(void);

/* A press rebuilds the page, not just the list. refresh() cleans the body and redraws the readings, and the READ NOW
 * row is added after it - so a press that called refresh() deleted the row that was pressed and drew a page with no way
 * to read again. The frame the press probe produced after this row was converted is the evidence: READ NOW, its line
 * and its chevron were gone from the page the press left behind. */
static void refresh_cb(lv_event_t *e) { (void)e; page_fill(); }

static void refresh(void)
{
    if (!s_body) return;
    lv_obj_clean(s_body);
    const size_t n = hb_hal_sensor_count();
    if (!n) {
        lv_obj_t *w = hb_label(s_body, "No sensor detected on the bus.", HB_C_WARN, hb_font_for_cell(5));
        lv_label_set_long_mode(w, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(w, lv_pct(100));
        lv_obj_set_style_pad_left(w, 2, 0);
        return;
    }
    for (size_t i = 0; i < n; i++) {
        char label[24] = "", unit[8] = "";
        float v = 0;
        const hb_result_t r = hb_hal_sensor_read(i, label, sizeof(label), &v, unit, sizeof(unit));
        if (r == HB_OK) {
            char val[32], num[16];
            /* Q843: fixed-point, because the device links newlib's nano format and has no %f. Same shape on the glass. */
            hb_fmt_dec(num, sizeof num, v, 1);
            snprintf(val, sizeof(val), "%s %s", num, unit);
            hb_sheet_row(s_body, label, NULL, val, HB_C_TXT, false);
        } else if (r == HB_ERR_NO_HW) {
            /* The probe found a chip this build has no driver for. Name the chip and say so; "driver pending" told the
             * user nothing they could act on. */
            char why[40];
            snprintf(why, sizeof why, "no driver: %.24s", hb_hal_sensor_chip(i));
            hb_sheet_row(s_body, label, NULL, why, HB_C_WARN, false);
        } else {
            hb_sheet_row(s_body, label, NULL, "read failed", HB_C_DANGER, false);
        }
    }
}

static void page_fill(void)
{
    const int16_t W = (int16_t)lv_display_get_horizontal_resolution(NULL);
    const int16_t H = (int16_t)(lv_display_get_vertical_resolution(NULL) - HB_STRIP_H);
    const lv_font_t *df = hb_font_for_cell(7);
    const int16_t foot_h = (int16_t)hb_sheet_foot_h();
    const int16_t foot_y = (int16_t)(H - foot_h);
    char word[24];

    head_word(word, sizeof word);
    hb_sheet_page_t pg;
    hb_sheet_page_begin(&pg, s_parent, "QAREEN > LAB > SENSORS", "SENSORS", word);
    s_page = pg.page;
    s_body = pg.body;
    refresh();
    {
        /* The press is a row, the sheet's shape for an action. */
        lv_obj_t *r = hb_sheet_row(s_body, "READ NOW", "Take a fresh reading from every sensor", "PRESS", HB_C_BLUE, true);
        if (r) { lv_obj_add_flag(r, LV_OBJ_FLAG_CLICKABLE); lv_obj_add_event_cb(r, refresh_cb, LV_EVENT_CLICKED, NULL); }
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
    .id = "sensors", .name = "Sensors", .summary = "I2C sensor inventory and readings",
    .cat = HB_CAT_LAB, .perms = 0, .icon = "sensors", .view = view,
};

void hb_app_sensors_register(void) { hb_app_register(&APP); }
