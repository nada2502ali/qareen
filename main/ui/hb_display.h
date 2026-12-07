#pragma once
#include "lvgl.h"
void hb_display_init(void);
/* Attach the focus group the UI created to the input device. Called from the UI
 * once the launcher exists, because the group belongs to the UI, not to LVGL. */
void hb_display_attach_group(lv_group_t *g);
void hb_display_tick(void);
