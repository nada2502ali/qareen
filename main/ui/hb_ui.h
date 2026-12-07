#pragma once
#include "lvgl.h"
#include "hb_types.h"

void hb_ui_init(void);
void hb_ui_boot(void);
void hb_ui_show_home(void);
void hb_ui_open_app(const char *id);
void hb_ui_show_settings(void);
void hb_ui_back(void);
void hb_ui_tick(void);
void hb_ui_activity_refresh(void);
lv_obj_t *hb_ui_content(void);
const char *hb_ui_current_app(void);

// helpers shared by application screens
lv_obj_t *hb_ui_header(lv_obj_t *parent, const char *title, const char *chip, uint32_t chip_color);
lv_obj_t *hb_ui_workspace(lv_obj_t *parent);
lv_obj_t *hb_ui_action_bar(lv_obj_t *parent);
lv_obj_t *hb_ui_activity(lv_obj_t *parent);

/* The focus group every focusable screen object joins. */
lv_group_t *hb_ui_group(void);

/* Called by the lock screen when the PIN is accepted, or when a new one is set. */
void hb_ui_unlock_done(void);
void hb_ui_show_lock(bool set_mode);

/* Rebuild the settings page in place after a toggle. */
void hb_ui_refresh_settings(void);
