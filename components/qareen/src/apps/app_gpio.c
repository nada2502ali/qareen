#include "hb_apps.h"
#include "hb_hal.h"
#include <stdio.h>

static lv_obj_t *s_val;
static int s_pin = 5;
static int s_level;

static void toggle_cb(lv_event_t *e)
{
    (void)e;
    s_level = !s_level;
    hb_hal_gpio_config(s_pin, true);
    hb_hal_gpio_write(s_pin, s_level);
    char b[32];
    snprintf(b, sizeof(b), "GPIO %d = %d", s_pin, s_level);
    lv_label_set_text(s_val, b);
}

static void read_cb(lv_event_t *e)
{
    (void)e;
    int lvl = 0;
    hb_hal_gpio_config(s_pin, false);
    hb_hal_gpio_read(s_pin, &lvl);
    char b[32];
    snprintf(b, sizeof(b), "GPIO %d reads %d", s_pin, lvl);
    lv_label_set_text(s_val, b);
}

static lv_obj_t *view(lv_obj_t *parent)
{
    lv_obj_t *p = hb_app_panel(parent, "PIN CONTROL", 130);
    lv_obj_t *body = lv_obj_create(p);
    lv_obj_remove_style_all(body);
    lv_obj_set_size(body, lv_pct(100), 94);
    lv_obj_align(body, LV_ALIGN_TOP_LEFT, 0, 20);
    lv_obj_set_flex_flow(body, LV_FLEX_FLOW_COLUMN);
    char b[24];
    snprintf(b, sizeof(b), "GPIO %d", s_pin);
    hb_app_row(body, "Pin", b, HB_C_TXT);
    hb_app_row(body, "Mode", "in / out", HB_C_TXT2);
    hb_app_row(body, "Safety", "no drive on boot", HB_C_OK);
    s_val = hb_app_note(parent, "idle", HB_C_TXT2);
    lv_obj_t *bar = hb_app_panel(parent, NULL, 44);
    lv_obj_set_flex_flow(bar, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(bar, 8, 0);
    hb_button(bar, "TOGGLE", HB_C_BLUE, toggle_cb, NULL);
    hb_button(bar, "READ", HB_C_CYAN, read_cb, NULL);
    return p;
}

static const hb_app_t APP = {
    .id = "gpio", .name = "GPIO", .summary = "Pin control and readback",
    .cat = HB_CAT_LAB, .perms = HB_PERM_HW_GPIO, .icon = "gpio", .view = view,
};

void hb_app_gpio_register(void) { hb_app_register(&APP); }
