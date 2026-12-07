#pragma once
#include "lvgl.h"
#include "hb_app.h"
#include "hb_theme.h"
#include "hb_widgets.h"

void hb_apps_register_all(void);

lv_obj_t *hb_app_panel(lv_obj_t *parent, const char *title, int h);
int hb_app_region_h(void);
void hb_app_body_fit(lv_obj_t *body);
lv_obj_t *hb_app_bar(lv_obj_t *parent);
int hb_app_row_h(void);
int hb_app_panel_chrome(void);
int hb_app_body_for(int bar_h);
lv_obj_t *hb_app_body_h(lv_obj_t *panel, int h);
lv_obj_t *hb_app_row(lv_obj_t *parent, const char *left, const char *right, uint32_t color);
lv_obj_t *hb_app_note(lv_obj_t *parent, const char *text, uint32_t color);
