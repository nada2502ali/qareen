#pragma once
#include "lvgl.h"
#include "hb_types.h"
/* Returns HB_OK when a display exists and LVGL has buffers to draw into. A board
 * that cannot allocate them returns an error, and the caller must not build the
 * UI: every widget would be created against a NULL screen. */
hb_result_t hb_display_init(void);
/* Attach the focus group the UI created to the input device. Called from the UI
 * once the launcher exists, because the group belongs to the UI, not to LVGL. */
void hb_display_attach_group(lv_group_t *g);
void hb_display_tick(void);
