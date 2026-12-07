#include "hb_board_profile.h"
#include "hb_hal.h"
#include "hb_log.h"
#include "sdkconfig.h"
#include <string.h>

// Pin maps come from the vendor's own documentation; docs/REPO.md repeats the
// exact pages. Do not edit a pin here without re-reading the source.
static const hb_board_profile_t s_profiles[] = {
    {
        .id = "t-embed-cc1101", .name = "LilyGo T-Embed CC1101",
        .doc = "wiki.lilygo.cc t-embed-cc1101 + LilyGo/T-Embed-CC1101 README",
        .panel_bus = HB_PANEL_ST7789_SPI, .width = 170, .height = 320,
        .swap_xy = true, .mirror_x = true, .mirror_y = false, .invert = true, .no_reset = true,
        .cs = 41, .dc = 16, .sclk = 11, .mosi = 9, .rst = -1, .bl = 21,
        .input = HB_INPUT_ENCODER, .in_a = 4, .in_b = 5, .in_key = 0,
        .devices = HB_DEV_CC1101 | HB_DEV_PN532 | HB_DEV_IR | HB_DEV_ENCODER | HB_DEV_SD | HB_DEV_BATTERY,
        .radio_cs = 44, .radio_irq = 43, .radio_sw0 = 48, .radio_sw1 = 47,
        .i2c_sda = 8, .i2c_scl = 18, .sd_cs = 39, .sd_mosi = 9, .sd_miso = 10, .sd_sclk = 11,
        .pwr_en = 15, .batt_adc = -1,
    },
    {
        .id = "t-deck", .name = "LilyGo T-Deck",
        .doc = "wiki.lilygo.cc t-deck Pin Mapping",
        .panel_bus = HB_PANEL_ST7789_SPI, .width = 320, .height = 240,
        .swap_xy = false, .mirror_x = true, .mirror_y = true, .invert = true, .no_reset = true,
        .cs = 12, .dc = 11, .sclk = 40, .mosi = 41, .rst = -1, .bl = 42,
        .input = HB_INPUT_TRACKBALL, .in_a = 3, .in_b = 2, .in_key = 0,
        .devices = HB_DEV_SX1262 | HB_DEV_KEYBOARD | HB_DEV_TRACKBALL | HB_DEV_SD | HB_DEV_BATTERY,
        .radio_cs = 9, .radio_busy = 13, .radio_rst = 17, .radio_dio1 = 45,
        .i2c_sda = 18, .i2c_scl = 8, .sd_cs = 39, .sd_mosi = 41, .sd_miso = 38, .sd_sclk = 40,
        .pwr_en = 10, .batt_adc = 4,
    },
    {
        .id = "t-display-s3", .name = "LilyGo T-Display S3",
        .doc = "wiki.lilygo.cc t-display-s3 pin table, 8-bit parallel",
        .panel_bus = HB_PANEL_ST7789_I80, .width = 170, .height = 320,
        .swap_xy = true, .mirror_x = true, .mirror_y = false, .invert = true, .no_reset = false,
        .cs = 6, .dc = 7, .sclk = -1, .mosi = -1, .rst = 5, .bl = 38,
        .data = { 39, 40, 41, 42, 45, 46, 47, 48 }, .wr = 8, .rd = 9,
        .input = HB_INPUT_NONE,
        .devices = HB_DEV_SD,
        .i2c_sda = 18, .i2c_scl = 17, .sd_cs = -1, .pwr_en = 15, .batt_adc = 4,
    },
    {
        .id = "cardputer", .name = "M5Stack Cardputer",
        .doc = "docs.m5stack.com Cardputer PinMap",
        .panel_bus = HB_PANEL_ST7789_SPI, .width = 240, .height = 135,
        .swap_xy = false, .mirror_x = false, .mirror_y = false, .invert = false, .no_reset = false,
        .cs = 37, .dc = 34, .sclk = 36, .mosi = 35, .rst = 33, .bl = 38,
        .input = HB_INPUT_KEYBOARD_MATRIX,
        .devices = HB_DEV_KEYBOARD | HB_DEV_IR | HB_DEV_SD | HB_DEV_BATTERY,
        .i2c_sda = 2, .i2c_scl = 1, .sd_cs = 12, .sd_mosi = 14, .sd_miso = 39, .sd_sclk = 40,
        .pwr_en = -1, .batt_adc = 10,
    },
    {
        // The base T-Embed: 1.9" ST7789V, 24-step encoder, seven APA102 LEDs,
        // ES7210 mic and MAX98357A speaker, SD. No radio and no NFC - those are
        // the CC1101 variant above, and claiming them here would be a pin map
        // for a different board.
        .id = "t-embed", .name = "LilyGo T-Embed",
        .doc = "LilyGo/T-Embed examples/factory/pin_config.h (main branch, read 2026-12-07)",
        .panel_bus = HB_PANEL_ST7789_SPI, .width = 170, .height = 320,
        .swap_xy = true, .mirror_x = true, .mirror_y = false, .invert = true, .no_reset = false,
        .cs = 10, .dc = 13, .sclk = 12, .mosi = 11, .rst = 9, .bl = 15,
        .input = HB_INPUT_ENCODER, .in_a = 2, .in_b = 1, .in_key = 0,
        .devices = HB_DEV_ENCODER | HB_DEV_SD | HB_DEV_BATTERY,
        .i2c_sda = 18, .i2c_scl = 8, .sd_cs = 39, .sd_mosi = 41, .sd_miso = 38, .sd_sclk = 40,
        .pwr_en = 46, .batt_adc = 4,
    },
    {
        .id = "safe-s3", .name = "Generic ESP32-S3 (safe profile)",
        .doc = "fallback: no panel, no radios, serial log only",
        .panel_bus = HB_PANEL_NONE, .width = 0, .height = 0,
        .input = HB_INPUT_NONE,
        .devices = HB_DEV_NONE,
        .i2c_sda = -1, .i2c_scl = -1, .sd_cs = -1, .pwr_en = -1, .batt_adc = -1,
    },
};

#define NPROF (sizeof(s_profiles) / sizeof(s_profiles[0]))

// Only these claims can be proven at boot. A missing SD card or an unplugged
// antenna is not a board defect, so those stay out of the mask.
#define HB_DEV_PROBE_MASK (HB_DEV_CC1101 | HB_DEV_SX1262 | HB_DEV_PN532)

static const hb_board_profile_t *s_active = &s_profiles[NPROF - 1];
static const hb_board_profile_t *s_built;
static uint32_t s_found;
static bool s_confirmed;
static uint32_t s_missing;

static const hb_board_profile_t *built_profile(void)
{
#if CONFIG_HB_BOARD_T_EMBED_CC1101
    return &s_profiles[0];
#elif CONFIG_HB_BOARD_T_DECK
    return &s_profiles[1];
#elif CONFIG_HB_BOARD_T_DISPLAY_S3
    return &s_profiles[2];
#elif CONFIG_HB_BOARD_CARDPUTER
    return &s_profiles[3];
#elif CONFIG_HB_BOARD_T_EMBED
    return &s_profiles[4];
#else
    return &s_profiles[NPROF - 1];
#endif
}

hb_size_class_t hb_size_class_for(uint16_t w, uint16_t h)
{
    uint32_t long_side = w > h ? w : h;
    uint32_t short_side = w > h ? h : w;
    // Same thresholds as hb_geo_class in the design system, so the profile's
    // class and the layout's class can never disagree.
    (void)long_side;
    if (short_side <= 180) return HB_SIZE_SMALL;
    if (short_side <= 260) return HB_SIZE_MEDIUM;
    if (short_side <= 520) return HB_SIZE_LARGE;
    return HB_SIZE_XL;
}

const char *hb_size_class_name(hb_size_class_t c)
{
    switch (c) {
    case HB_SIZE_SMALL: return "small";
    case HB_SIZE_MEDIUM: return "medium";
    case HB_SIZE_LARGE: return "large";
    default: return "xl";
    }
}

void hb_profile_init(void)
{
    s_built = built_profile();
    s_active = s_built;
    s_found = 0;
    s_missing = 0;
    s_confirmed = false;
    ((hb_board_profile_t *)s_built)->size_class = hb_size_class_for(s_built->width, s_built->height);
    HB_LOGI("board", "built for %s (%s), %ux%u size class %s", s_built->id, s_built->name,
            s_built->width, s_built->height, hb_size_class_name(s_built->size_class));
}

const hb_board_profile_t *hb_profile_active(void) { return s_active; }
const hb_board_profile_t *hb_profile_built(void) { return s_built ? s_built : built_profile(); }
bool hb_profile_confirmed(void) { return s_confirmed; }
uint32_t hb_profile_missing(void) { return s_missing; }

void hb_profile_report_found(uint32_t found)
{
    s_found = found;
    if (!s_built) return;
    uint32_t claimed = s_built->devices & HB_DEV_PROBE_MASK;
    s_missing = claimed & ~found;
    s_confirmed = (s_missing == 0);

    // External RAM is part of what a board claims. A missing die does not make the
    // board unusable, so it is reported and the boot continues; the UI says so too.
    if (hb_hal_board_psram_present()) {
        HB_LOGI("board", "psram %lu KB available", (unsigned long)hb_hal_board_psram_total_kb());
    } else {
        HB_LOGW("board", "no psram: running on internal RAM only, draw buffers fall back");
    }

    if (s_confirmed) {
        s_active = s_built;
        HB_LOGI("board", "%s confirmed, claimed devices 0x%x all answered", s_built->id,
                (unsigned)s_built->devices);
        return;
    }

    // A board that does not answer for what it claims runs the safe profile:
    // no radios, no panel claims. A headless boot beats a device that reports
    // hardware it cannot drive.
    HB_LOGW("board", "%s missing devices 0x%x, running safe profile",
            s_built ? s_built->id : "?", (unsigned)s_missing);
    s_active = &s_profiles[NPROF - 1];
}

size_t hb_profile_all(const hb_board_profile_t **out, size_t max)
{
    size_t n = NPROF < max ? NPROF : max;
    for (size_t i = 0; i < n; i++) out[i] = &s_profiles[i];
    return n;
}

const char *hb_profile_dev_name(uint32_t dev)
{
    switch (dev) {
    case HB_DEV_CC1101: return "CC1101";
    case HB_DEV_SX1262: return "SX1262";
    case HB_DEV_PN532: return "PN532";
    case HB_DEV_IR: return "IR";
    case HB_DEV_KEYBOARD: return "keyboard";
    case HB_DEV_TRACKBALL: return "trackball";
    case HB_DEV_ENCODER: return "encoder";
    case HB_DEV_SD: return "SD";
    case HB_DEV_BATTERY: return "battery";
    default: return "?";
    }
}
