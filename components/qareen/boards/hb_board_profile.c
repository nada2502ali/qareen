#include "hb_board_profile.h"
#include "hb_hal.h"
#include "hb_log.h"
#ifndef HB_HOST_BUILD
#include "sdkconfig.h"   // the device build names the profile from Kconfig
#endif
#include <string.h>

// Pin maps come from the vendor's own documentation; docs/REPO.md repeats the
// exact pages. Do not edit a pin here without re-reading the source.
// The table is generated from components/qareen/boards/manifests/*.json by
// tools/boardgen.py. Adding a board is a manifest file and one run of that
// script; nothing here is hand-edited.
#include "hb_manifest_gen.c"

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

const hb_board_profile_t *hb_profile_active(void)
{
    /* The active profile is a static that only hb_profile_init() assigns, and
     * several callers reach for it before the board bring-up has run - the panel
     * is one, the power code another. A NULL here used to read as "this board has
     * no panel driver", which sends whoever reads the log after a missing driver
     * instead of a missing call. The built-in profile is compiled in, so there is
     * nothing to wait for: initialise on first use. */
    if (!s_active) hb_profile_init();
    return s_active;
}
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
