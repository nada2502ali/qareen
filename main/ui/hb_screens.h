#pragma once
#include "lvgl.h"
void hb_screen_home_build(lv_obj_t *parent);
/* The first tile that can open, for the initial focus. NULL before the build. */
lv_obj_t *hb_screen_home_first(void);
/* The device lock: verify mode, or set mode which asks for the PIN twice. */
void hb_screen_lock_build(lv_obj_t *parent, bool set_mode);
void hb_lock_ui_key(uint32_t key);
void hb_screen_settings_build(lv_obj_t *parent);
void hb_screen_boot_build(lv_obj_t *parent);
void hb_screen_boot_force_stage(int stage);
int hb_screen_boot_stage(void);
