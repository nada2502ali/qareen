#include "hb_caps.h"
#include "hb_board_profile.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

// App id to required capability. One table, so the mapping can be reviewed in
// one place instead of being scattered through sixteen registrations.
// A zero requirement means the app is software-only: every board gets it.
static const struct { const char *id; uint32_t needs; } s_needs[] = {
    { "wifi",     0 },
    { "ble",      0 },
    { "subghz",   HB_DEV_SX1262 },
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
// The render harness has no board, so it is told which one to pretend to be.
// This is the only place a board capability set comes from anywhere but a probe.
static const hb_caps_t s_host[] = {
    { "t-deck",         HB_DEV_SX1262 | HB_DEV_SD | HB_DEV_BATTERY | HB_DEV_KEYBOARD | HB_DEV_TRACKBALL, 320, 240 },
    { "t-display-s3",   HB_DEV_SD, 170, 320 },
    // Not a supported target (D97): there is no pin map for this board anywhere in
    // the tree, so it has no manifest and no input. The row stays because the render
    // harness draws 240x240 frames and that is the only layout evidence we have for
    // a panel that size. A person cannot operate a t-watch-s3 with this firmware.
    { "t-watch-s3",     HB_DEV_BATTERY, 240, 240 },
    { "cardputer",      HB_DEV_KEYBOARD | HB_DEV_IR | HB_DEV_SD | HB_DEV_BATTERY, 240, 135 },
    { "t-embed",        HB_DEV_ENCODER | HB_DEV_SD | HB_DEV_BATTERY, 170, 320 },
    /* Q232: this row was missing, so the sweep's manifest list named t-embed-cc1101 and the harness
     * quietly answered with s_host[0] - a t-deck frame, 320x240, filed under a 170x320 board's name.
     * Every frame that board ever had was a picture of a different panel. */
    { "t-embed-cc1101", HB_DEV_CC1101 | HB_DEV_PN532 | HB_DEV_IR | HB_DEV_ENCODER | HB_DEV_SD | HB_DEV_BATTERY, 170, 320 },
};
const hb_caps_t *hb_caps_active(void)
{
    const char *b = getenv("HB_BOARD");
    if (!b || !*b) b = "t-deck";
    for (size_t i = 0; i < sizeof(s_host) / sizeof(s_host[0]); i++)
        if (strcmp(s_host[i].board, b) == 0) return &s_host[i];
    /* Q232: this returned s_host[0] - t-deck - for any id it did not find, so a typo in a generated
     * board list rendered a t-deck frame and every gate passed on a panel nobody had asked for. A
     * harness that quietly substitutes a different device is the same class as a sweep that runs a
     * stale binary: the pass is about something other than what the run claims. */
    fprintf(stderr, "hb_caps: unknown board '%s' - the harness will not substitute another panel\n", b);
    exit(2);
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

bool hb_caps_app_available(const char *app_id)
{
    if (!app_id) return false;
    for (size_t i = 0; i < sizeof(s_needs) / sizeof(s_needs[0]); i++)
        if (strcmp(s_needs[i].id, app_id) == 0) return hb_caps_has(s_needs[i].needs);
    return true;    // an app with no entry is software-only until it says otherwise
}

size_t hb_caps_hidden_count(void)
{
    size_t n = 0;
    for (size_t i = 0; i < sizeof(s_needs) / sizeof(s_needs[0]); i++)
        if (!hb_caps_has(s_needs[i].needs)) n++;
    return n;
}
