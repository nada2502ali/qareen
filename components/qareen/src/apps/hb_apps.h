#pragma once
#include "lvgl.h"
#include "hb_app.h"
#include "hb_theme.h"
#include "hb_widgets.h"

void hb_apps_register_all(void);

lv_obj_t *hb_app_panel(lv_obj_t *parent, const char *title, int h);
int hb_app_region_h(void);
/* Q262: what did not fit on the page being built - a row the body could not hold, a bar wider than its
 * row, a label cut in its cell, a row whose source could not be recorded - as one note, or "" when the page
 * is as designed. hb_app_fit_sink() names the surface that draws it: the chip that carries the page's claim,
 * which is the header band where there is one and the app box where there is not. The note is reset at the
 * start of every page, so a page never shows a condition from the page before it. */
int hb_app_bar_overflow(void);
int hb_app_label_overflow(void);
void hb_app_bar_check(lv_obj_t *bar);
int hb_app_body_compact(void);
void hb_app_fit_reset(void);
const char *hb_app_fit_note(void);
const char *hb_app_fit_short(void);
void hb_app_fit_sink(void (*fn)(const char *note));
void hb_app_body_fit(lv_obj_t *body);
lv_obj_t *hb_app_bar(lv_obj_t *parent);
int hb_app_row_h(void);
int hb_app_body_bottom(void);
void hb_app_body_bottom_reset(void);
int hb_app_panel_chrome(void);
int hb_app_body_for(int bar_h);
lv_obj_t *hb_app_body_h(lv_obj_t *panel, int h);
lv_obj_t *hb_app_row(lv_obj_t *parent, const char *left, const char *right, uint32_t color);
/* The text this row's label was built with, or NULL. The frame checker compares it
 * with what the toolkit drew: a row label is the one string that may not be cut. */
const char *hb_app_row_label_src(const lv_obj_t *o);
lv_obj_t *hb_app_note(lv_obj_t *parent, const char *text, uint32_t color);
