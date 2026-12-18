#include "hb_caps.h"
#include "hb_board_profile.h"
#include "hb_hal.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

// App id to required capability. One table, so the mapping can be reviewed in
// one place instead of being scattered through sixteen registrations.
// A zero requirement means the app is software-only: every board gets it.
static const struct { const char *id; uint32_t needs; } s_needs[] = {
    { "wifi",     0 },
    { "ble",      0 },
    { "subghz",   HB_DEV_CC1101 },   /* Q342: the app draws the CC1101 status path and nothing else. Gated on the
                                     * SX1262 it was hidden from the one board that carries the radio it reads, and
                                     * appeared only on boards with a chip it never opens. */
    { "nfc",      HB_DEV_PN532 },
    { "ir",       HB_DEV_IR },
    { "gpio",     0 },
    { "sensors",  0 },
    { "defense",  0 },
    { "csi",      0 },
    { "monitor",  0 },
    { "mission",  0 },
    { "recon",    0 },
    { "files",    HB_DEV_SD },
    { "logs",     0 },
    { "terminal", 0 },
    { "settings", 0 },
};

#ifdef HB_HOST_BUILD
/* One table, and it is the generated one: boardgen.py writes s_profiles from the manifests, and the harness asks
 * that table which board it is drawing. There used to be a second table here, s_host[], carrying a board id, a
 * device bitmask and a panel size per row, and it had drifted from the manifests in four of its six rows:
 *
 *   - it gave the Cardputer HB_DEV_IR, and no manifest declares an IR part on that board;
 *   - it gave the T-Embed CC1101 HB_DEV_BATTERY and HB_DEV_FUEL_GAUGE, which the manifest did not declare yet even
 *     though the vendor names a BQ27220 gauge on the I2C bus (docs/BOARD_PINS_SOURCES.md);
 *   - it withheld the HB_DEV_BATTERY the T-Display S3's manifest does declare;
 *   - it carried t-watch-s3, a row with no manifest, no pin map and no input anywhere in the tree.
 *
 * The drift is not symmetric, and that is why copying one table into the other was never the fix: on the CC1101
 * board the harness was AHEAD of the manifest and on the Cardputer it was behind, so either direction of copy
 * deletes a true row or invents a part. Two owners of one fact disagree again the next time either is edited; the
 * answer is one owner, and it is the file a board already is.
 *
 * The board is named by HB_BOARD and resolved through hb_profile_by_id() - the same table the device build selects
 * from, and the same one the harness already uses for the panel size, the input model and the pin claims
 * (hb_profile_select, main_render.c). An id that is not in the table stops the run: a harness that quietly
 * substitutes another panel renders a frame about a device nobody asked for (Q232).
 */
const hb_caps_t *hb_caps_active(void)
{
    static hb_caps_t s_caps;
    const char *b = getenv("HB_BOARD");
    if (!b || !*b) b = "t-deck";
    const hb_board_profile_t *p = hb_profile_by_id(b);
    if (!p) {
        /* Q232: this used to answer with s_host[0] - t-deck - for any id it did not find, so a typo in a
         * generated board list rendered a t-deck frame and every gate passed on a panel nobody had asked for. A
         * harness that quietly substitutes a different device is the same class as a sweep that runs a stale
         * binary: the pass is about something other than what the run claims. */
        fprintf(stderr, "hb_caps: unknown board '%s' - the harness will not substitute another panel\n", b);
        exit(2);
    }
    /* The profile is selected here as well as in main_render.c, so a caller that asks for capabilities before the
     * renderer names its board cannot get one board's devices beside another board's panel. */
    hb_profile_select(b);
    s_caps.board = p->id;
    s_caps.devices = p->devices;
    s_caps.width = p->width;
    s_caps.height = p->height;
    return &s_caps;
}
#else
static hb_caps_t s_caps;
const hb_caps_t *hb_caps_active(void)
{
    const hb_board_profile_t *p = hb_profile_active();
    s_caps.board = p ? p->id : "?";
    s_caps.devices = p ? p->devices : 0;
    s_caps.width = p ? p->width : 0;
    s_caps.height = p ? p->height : 0;
    return &s_caps;
}
#endif

bool hb_caps_has(uint32_t dev)
{
    if (dev == 0) return true;
    return (hb_caps_active()->devices & dev) == dev;
}

/* Q458: an app can need something the manifest cannot answer. HB_DEV_SD is a hardware fact - the board has a slot -
 * and it is not a claim that this firmware can put anything in it: the tree has no sdmmc, sdspi or ff_diskio path at
 * all, so gating Files on the manifest bit offered an app whose storage could not exist on any of the five boards.
 * Availability is the manifest AND the runtime fact, one line per app that has one, so the next such app has a place
 * to say so instead of a second condition hidden in a caller. */
static bool runtime_backed(const char *app_id)
{
    if (strcmp(app_id, "files") == 0) return hb_hal_storage_mounted();
    return true;
}

bool hb_caps_app_available(const char *app_id)
{
    if (!app_id) return false;
    for (size_t i = 0; i < sizeof(s_needs) / sizeof(s_needs[0]); i++)
        if (strcmp(s_needs[i].id, app_id) == 0)
            return hb_caps_has(s_needs[i].needs) && runtime_backed(s_needs[i].id);
    return true;    // an app with no entry is software-only until it says otherwise
}

size_t hb_caps_hidden_count(void)
{
    size_t n = 0;
    for (size_t i = 0; i < sizeof(s_needs) / sizeof(s_needs[0]); i++)
        if (!hb_caps_has(s_needs[i].needs) || !runtime_backed(s_needs[i].id)) n++;
    return n;
}
