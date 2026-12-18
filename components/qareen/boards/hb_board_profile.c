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
/* Q451 closed: the mask lives in the header now - one definition, because the boot asks the same question. */

static const hb_board_profile_t *s_active = &s_profiles[HB_SAFE_PROFILE_INDEX];
static const hb_board_profile_t *s_built;
static uint32_t s_found;
static bool s_confirmed;
static uint32_t s_missing;

/* built_profile() is generated into hb_manifest_gen.c from the same manifest list that produces the
 * table above, so a board's Kconfig symbol and its row cannot disagree. It used to be hand-written here
 * with table positions in it: every branch named another board's profile, there was no branch for
 * HB_BOARD_SAFE_S3 at all, and both fallbacks ran t-embed while the log said "running safe profile".
 * The cause of the first is worth keeping: the table is sorted by manifest file name, and the dash in
 * t-embed-cc1101.json sorts below the dot in t-embed.json, so t-embed-cc1101 is the fifth row and
 * t-embed the sixth - the chain was written as though t-embed came last.
 * host/tests/test_board_order.c resolves every Kconfig option through this selector and fails on a
 * missing branch, which is the check that would have caught it. */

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

/* The active profile, chosen rather than assumed. The render harness draws a board it was told to draw, and every
 * page that reads hb_profile_active() - the input model, the size class, the pin claims - was reporting the safe
 * profile instead, so a settings page on an encoder board said "none" while the panel around it was the board's.
 * One owner: the harness names the board once, here, and nothing downstream keeps a second copy. */
void hb_profile_select(const char *id)
{
    const hb_board_profile_t *p = id && id[0] ? hb_profile_by_id(id) : NULL;
    if (p) { s_active = p; s_built = p; }
}

void hb_profile_init(void)
{
    s_built = built_profile();
    s_active = s_built;
    s_found = 0;
    s_missing = 0;
    s_confirmed = false;
    /* The size class is computed for this line and not stored. It used to be cast into the generated
     * table, which is const: on a board that table is in flash, so the store faults or the optimiser
     * drops it, and on the host it segfaulted the renderer the first time anything called this. Nothing
     * but this line ever read the field, so nothing needs to keep it - and a generated artifact that
     * code writes to is a generated artifact that drifts from its generator. */
    HB_LOGI("board", "built for %s (%s), %ux%u size class %s", s_built->id, s_built->name,
            s_built->width, s_built->height,
            hb_size_class_name(hb_size_class_for(s_built->width, s_built->height)));
}

/* Q460 closed: the profile a name refers to, for a caller that is drawing a board it was told to draw rather than the
 * one this binary was built for. The render harness is that caller: it is compiled for the safe profile and told
 * HB_BOARD, so it has to ask the generated table which surface that board has instead of keeping a second copy
 * of the manifests in the harness. */
const hb_board_profile_t *hb_profile_by_id(const char *id)
{
    if (!id || !id[0]) return NULL;
    for (size_t i = 0; i < NPROF; i++)
        if (strcmp(s_profiles[i].id, id) == 0) return &s_profiles[i];
    return NULL;
}

const hb_board_profile_t *hb_profile_active(void)
{
    /* No initialise-on-first-use guard: s_active is statically initialised to the safe profile, so it
     * can never be NULL and the guard could never fire. It read as a check and was decoration, which is
     * the same defect as a document that describes a gate nobody runs. What a caller gets before
     * hb_profile_init() is the safe profile - the one that claims nothing - and hb_profile_init()
     * replaces it with the profile the firmware was built for. */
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
    //
    // What that costs the person holding it, because this line reads like a log
    // entry and is not one: the safe profile has no panel driver, so
    // hb_display_init() keeps its 800x480 defaults, builds the whole UI at that
    // size and flushes it into buffers no panel reads. The screen is black and it
    // is drawing - "a screen that cannot be seen", not "no display" (that
    // sentence, in qareen.c, only prints when the draw buffer itself fails). The
    // only witness is the console over USB. So a probe that answers for the wrong
    // part is the difference between a device and a dark one, which is why the
    // T-Deck's missing SX1262 probe was a board that never booted rather than a
    // row in a register.
    HB_LOGW("board", "%s missing devices 0x%x, running safe profile",
            s_built ? s_built->id : "?", (unsigned)s_missing);
    /* Not-found lands on the profile that claims nothing. It used to land on the last entry in the
     * table, t-embed, while this very line said "running safe profile". */
    s_active = &s_profiles[HB_SAFE_PROFILE_INDEX];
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
