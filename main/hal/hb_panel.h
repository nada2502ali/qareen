#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "hb_types.h"

// Panel bring-up for the active board profile. Real esp_lcd drivers, not a
// placeholder: SPI ST7789 for T-Embed CC1101, T-Deck and Cardputer, 8-bit
// parallel ST7789 for T-Display S3.
hb_result_t hb_panel_init(void);
bool hb_panel_ready(void);
int hb_panel_width(void);
int hb_panel_height(void);
void hb_panel_flush(int x1, int y1, int x2, int y2, const void *px);
void hb_panel_backlight(bool on);
