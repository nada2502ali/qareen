#pragma once
#include "lvgl.h"
#include "hb_app.h"
#include "hb_theme.h"
#include "hb_widgets.h"

void hb_apps_register_all(void);

lv_obj_t *hb_app_panel(lv_obj_t *parent, const char *title, int h);
int hb_app_region_h(void);
/* Whether the last hb_app_body_for() had to drop the section header, the gap and the card chrome to give
 * the record three whole rows, and how many pixels it is still short of them (0 when it is not). A view
 * that gets a non-zero shortfall is a page the record does not fit on, and the harness says so out loud. */
int hb_app_bar_overflow(void);
int hb_app_label_overflow(void);
void hb_app_bar_check(lv_obj_t *bar);
int hb_app_body_compact(void);
int hb_app_body_shortfall(void);
void hb_app_body_fit(lv_obj_t *body);
lv_obj_t *hb_app_bar(lv_obj_t *parent);
int hb_app_row_h(void);
int hb_app_panel_bottom(void);
void hb_app_panel_bottom_reset(void);
int hb_app_panel_chrome(void);
int hb_app_body_for(int bar_h);
lv_obj_t *hb_app_body_h(lv_obj_t *panel, int h);
lv_obj_t *hb_app_row(lv_obj_t *parent, const char *left, const char *right, uint32_t color);
/* The text this row's label was built with, or NULL. The frame checker compares it
 * with what the toolkit drew: a row label is the one string that may not be cut. */
const char *hb_app_row_label_src(const lv_obj_t *o);
lv_obj_t *hb_app_note(lv_obj_t *parent, const char *text, uint32_t color);
