#pragma once
#include "lvgl.h"
void hb_screen_home_build(lv_obj_t *parent);
void hb_screen_settings_build(lv_obj_t *parent);
void hb_screen_boot_build(lv_obj_t *parent);
void hb_screen_boot_force_stage(int stage);
int hb_screen_boot_stage(void);
