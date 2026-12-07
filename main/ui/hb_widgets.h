#pragma once
#include "lvgl.h"

typedef enum {
    HB_ICON_NONE = 0, HB_ICON_WIFI, HB_ICON_BLE, HB_ICON_RF, HB_ICON_NFC, HB_ICON_IR,
    HB_ICON_GPIO, HB_ICON_SENSORS, HB_ICON_FILES, HB_ICON_SETTINGS, HB_ICON_MONITOR,
    HB_ICON_DEFENSE, HB_ICON_MISSION, HB_ICON_TERMINAL, HB_ICON_HOME, HB_ICON_LOGS,
    HB_ICON_SHIELD, HB_ICON_BATTERY, HB_ICON_CLOCK, HB_ICON_CHIP, HB_ICON_BACK,
} hb_icon_t;

hb_icon_t hb_icon_from_key(const char *key);
lv_obj_t *hb_icon(lv_obj_t *parent, hb_icon_t icon, int size, uint32_t color);
lv_obj_t *hb_logo(lv_obj_t *parent, int size, uint32_t fill, uint32_t edge);
void hb_ctx_free_cb(lv_event_t *e);
lv_obj_t *hb_status_bar(lv_obj_t *parent);
void hb_status_bar_refresh(lv_obj_t *bar);
lv_obj_t *hb_card(lv_obj_t *parent, int w, int h, bool selected);
lv_obj_t *hb_chip(lv_obj_t *parent, const char *text, uint32_t color);
void hb_chip_set_text(lv_obj_t *chip, const char *text);
lv_obj_t *hb_label(lv_obj_t *parent, const char *text, uint32_t color, const lv_font_t *font);
lv_obj_t *hb_button(lv_obj_t *parent, const char *text, uint32_t color,
                    lv_event_cb_t cb, void *user);
lv_obj_t *hb_dock(lv_obj_t *parent, int active);
void hb_dock_set_active(lv_obj_t *dock, int idx);
lv_obj_t *hb_kv_row(lv_obj_t *parent, const char *key, const char *value, uint32_t vcolor);
lv_obj_t *hb_gauge(lv_obj_t *parent, int w, const char *label, const char *value,
                   int pct, uint32_t color);
