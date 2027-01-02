/* A4 NEIGHBOURHOOD: the app. It takes the radio lease, feeds the detector from the callback, and draws the inventory the
 * detector keeps - what is around, on which channel, how strong, and whether anything about it is badly configured. It
 * transmits nothing: the launch declares no scope and the only effect it takes is HB_EFFECT_RADIO_RX.
 *
 * The page's rules, from docs/DESIGN/neighbourhood.md:
 *  - the order is fixed when the page opens, by channel then by signal: a list that reorders while a person walks it
 *    with the ring is unusable;
 *  - a flag is a flag: WPS reads "advertised" or "not advertised", never "off", and a tripwire name says "looks like",
 *    never "is";
 *  - the load bar is frames per second with the span it measured beside it, never dBm;
 *  - the coverage line is on every state, because it is true in all of them;
 *  - the record drains on the poll, through the writer all the defensive pages share.
 */
#include "hb_apps.h"
#include "hb_detect.h"
#include "hb_oui.h"
#include "hb_findings.h"
#include "hb_finding_record.h"
#include "hb_sys.h"
#include "hb_hal.h"
#include "hb_region.h"
#include "hb_screens.h"
#include "hb_ui.h"
#include <stdio.h>
#ifndef HB_HOST_BUILD
#include <esp_timer.h>
#endif
#include <string.h>

#define NEIGHBOUR_QUIET_S 20u
#define NEIGHBOUR_ROWS    6      /* what a body holds without a scroll on the smallest panel */

static lv_obj_t *s_page;
static lv_obj_t *s_parent;
static hb_lease_t s_lease;
static bool s_held, s_monitoring, s_refused;
static char s_refusal[96];
static lv_timer_t *s_poll;
static uint16_t s_chan;
static uint32_t s_frames;
static uint32_t s_first_ms, s_last_ms;

/* The names an attack tool tends to use. A list of names is a heuristic and the row says "looks like", because a person
 * naming their own network "Free WiFi" is not an attack. */
static const char *const TRIPWIRE[] = { "Free Public WiFi", "FreeWiFi", "wifi_free", "Free Internet" };
#define TRIPWIRE_N (sizeof TRIPWIRE / sizeof TRIPWIRE[0])

static uint32_t now_ms(void)
{
#ifdef HB_HOST_BUILD
    return 0;
#else
    return (uint32_t)(esp_timer_get_time() / 1000);
#endif
}

static void frame_cb(const uint8_t *f, int len, int8_t rssi, uint8_t channel)
{
    if (len <= 0) return;
    const uint32_t t = now_ms();
    hb_finding_t out[8];
    const size_t n = hb_detect_feed_raw(f, (size_t)len, rssi, channel, t, out, 8);
    for (size_t i = 0; i < n; i++) hb_findings_add(&out[i], t);
    if (s_frames == 0) s_first_ms = t;
    s_last_ms = t;
    s_frames++;
}

static hb_result_t watch_begin(void)
{
    if (s_monitoring) return HB_OK;
    hb_hal_radio_reclaim("neighbour", "a watch of this app ended without giving the radio back");
    const hb_result_t ar = hb_hal_radio_acquire("neighbour", HB_RADIO_MONITOR, HB_EFFECT_RADIO_RX, 0, &s_lease);
    if (ar != HB_OK) {
        char what[96];
        if (ar == HB_ERR_BUSY) snprintf(what, sizeof(what), "the radio, held by %s", hb_hal_radio_owner());
        else snprintf(what, sizeof(what), "%s", hb_hal_radio_refusal() ? hb_hal_radio_refusal() : hb_result_name(ar));
        s_refused = true;
        snprintf(s_refusal, sizeof s_refusal, "%s", what);
        return hb_app_refuse(what);
    }
    s_held = true;
    const hb_region_policy_t *pol = hb_region_policy(hb_region_current());
    s_chan = pol->chan_min;
    s_frames = 0;
    s_first_ms = s_last_ms = 0;
    if (hb_hal_wifi_promiscuous("neighbour", true, frame_cb) != HB_OK) {
        s_refused = true;
        snprintf(s_refusal, sizeof s_refusal, "the monitor interface, which would not go into promiscuous mode");
        if (s_held) hb_hal_radio_give_back(&s_lease, &s_held, "neighbour");
        return hb_app_refuse(s_refusal);
    }
    if (hb_hal_wifi_set_channel("neighbour", s_chan) != HB_OK) {
        hb_hal_wifi_promiscuous("neighbour", false, NULL);
        s_refused = true;
        snprintf(s_refusal, sizeof s_refusal, "the receiver channel, which would not move");
        if (s_held) hb_hal_radio_give_back(&s_lease, &s_held, "neighbour");
        return hb_app_refuse(s_refusal);
    }
    s_refused = false;
    s_monitoring = true;
    return HB_OK;
}

static hb_result_t start_watch(void) { return watch_begin(); }

static void stop_watch(void)
{
    if (!s_monitoring) return;
    hb_hal_wifi_promiscuous("neighbour", false, NULL);
    if (s_held) hb_hal_radio_give_back(&s_lease, &s_held, "neighbour");
    s_monitoring = false;
}

typedef enum { NB_REFUSED = 0, NB_UNMEASURED, NB_LIST } nb_state_t;

static nb_state_t state_now(uint32_t t, size_t aps)
{
    if (s_refused || !s_monitoring) return NB_REFUSED;
    if (s_frames == 0 || (t - s_last_ms) >= NEIGHBOUR_QUIET_S * 1000u) return NB_UNMEASURED;
    return aps ? NB_LIST : NB_UNMEASURED;
}

static const char *state_name(nb_state_t s)
{
    return s == NB_REFUSED ? "DEGRADED" : s == NB_UNMEASURED ? "UNMEASURED" : "LIST";
}

static const char *sec_word(uint8_t cls)
{
    switch ((hb_sec_class_t)cls) {
    case HB_CLASS_OPEN: return "open";
    case HB_CLASS_WEP: return "WEP";
    case HB_CLASS_WPA2_PSK: return "WPA2";
    case HB_CLASS_WPA3_PSK: return "WPA3";
    case HB_CLASS_WPA3_PSK_TRANS: return "WPA3 trans";
    case HB_CLASS_OWE: return "OWE";
    case HB_CLASS_WPA2_ENT: return "WPA2-ENT";
    case HB_CLASS_WPA3_ENT: return "WPA3-ENT";
    default: return "?";
    }
}

static bool tripwire(const char *ssid)
{
    for (size_t i = 0; i < TRIPWIRE_N; i++)
        if (strcmp(ssid, TRIPWIRE[i]) == 0) return true;
    return false;
}

/* The page's one sentence. */
static void sentence(uint32_t t, const hb_ap_t *aps, size_t n, nb_state_t st, char *out, size_t cap)
{
    if (st == NB_REFUSED) {
        snprintf(out, cap, "%s", s_refusal[0] ? s_refusal : "the radio, which this app is not holding");
        return;
    }
    if (st == NB_UNMEASURED) {
        const uint32_t quiet = s_frames == 0 ? 0u : (t - s_last_ms) / 1000u;
        snprintf(out, cap, "no frame for %lu s on channel %u - not the same as an empty airspace",
                 (unsigned long)quiet, (unsigned)s_chan);
        return;
    }
    unsigned flags = 0;
    for (size_t i = 0; i < n; i++) {
        if (aps[i].cls == HB_CLASS_OPEN || aps[i].cls == HB_CLASS_WEP || aps[i].wps || tripwire(aps[i].ssid)) flags++;
    }
    if (flags) snprintf(out, cap, "%u access points, %u with something to fix", (unsigned)n, flags);
    else snprintf(out, cap, "%u access points, nothing to fix in them", (unsigned)n);
}

static void page_fill(void)
{
    const int16_t W = (int16_t)lv_display_get_horizontal_resolution(NULL);
    const int16_t H = (int16_t)(lv_display_get_vertical_resolution(NULL) - HB_STRIP_H);
    const lv_font_t *df = hb_font_for_cell(7);
    const int16_t foot_h = (int16_t)hb_sheet_foot_h();
    const int16_t foot_y = (int16_t)(H - foot_h);
    const uint32_t t = now_ms();
    char b[64], sent[192], sub[64];

    hb_ap_t aps[16];
    const size_t n = hb_detect_aps(aps, 16);
    const nb_state_t st = state_now(t, n);
    sentence(t, aps, n, st, sent, sizeof sent);

    hb_sheet_page_reserve(hb_sheet_say_h());
    hb_sheet_page_t pg;
    hb_sheet_page_begin(&pg, s_parent, "QAREEN > RADIO > NEIGHBOURHOOD", "NEIGHBOURHOOD", state_name(st));
    s_page = pg.page;
    hb_sheet_say_note(sent);
    {
        const int16_t band_h = (int16_t)hb_sheet_say_h();
        lv_obj_t *bl = hb_label(pg.page, sent, HB_C_WARN, hb_font_for_cell(5));
        lv_label_set_long_mode(bl, LV_LABEL_LONG_WRAP);
        lv_obj_set_pos(bl, 5, (lv_coord_t)(pg.body_y - band_h));
        lv_obj_set_size(bl, (lv_coord_t)(W - 10), band_h);
        lv_obj_set_style_pad_left(bl, 2, 0);
        lv_obj_set_style_pad_top(bl, 1, 0);
    }

    snprintf(b, sizeof(b), "%u", (unsigned)s_chan);
    hb_sheet_row_static(pg.body, "Channel", "the receiver's, not a sweep", b, HB_C_TXT2, false);

    /* One row per access point, in the order the inventory keeps: channel, then signal. The flags are the value; a row
     * with no flag says so rather than being blank, because a blank reads as "not measured". */
    for (size_t i = 0; i < n && i < NEIGHBOUR_ROWS; i++) {
        const hb_ap_t *a = &aps[i];
        char flag[32] = "";
        if (a->cls == HB_CLASS_OPEN) snprintf(flag, sizeof flag, "open");
        else if (a->cls == HB_CLASS_WEP) snprintf(flag, sizeof flag, "WEP");
        else if (a->wps) snprintf(flag, sizeof flag, "WPS");
        else if (tripwire(a->ssid)) snprintf(flag, sizeof flag, "looks like a tool");
        else snprintf(flag, sizeof flag, "no flag");
        /* A4's vendor column: the table's answer when it has one, and when it does not the words that say why - an
         * "unknown" alone would read as a vendor nobody has heard of rather than as a table this build does not carry. */
        const char *ven = hb_oui_vendor(a->bssid);
        if (ven) snprintf(sub, sizeof sub, "ch %u, %d dBm, %s, %s", (unsigned)a->chan, (int)a->rssi, sec_word(a->cls), ven);
        else snprintf(sub, sizeof sub, "ch %u, %d dBm, %s, unknown, %u-prefix table",
                      (unsigned)a->chan, (int)a->rssi, sec_word(a->cls), (unsigned)hb_oui_count());
        hb_sheet_row_static(pg.body, a->named && a->ssid[0] ? a->ssid : "(hidden)", sub, flag,
                            (a->cls == HB_CLASS_OPEN || a->cls == HB_CLASS_WEP) ? HB_C_DANGER
                            : (a->wps || tripwire(a->ssid)) ? HB_C_WARN : HB_C_TXT2, false);
    }

    /* The load: frames per second over the span it measured, with the span beside it. */
    {
        uint32_t fps = 0, span = 0;
        hb_detect_chan_load(s_chan, &fps, &span);
        snprintf(b, sizeof(b), "%lu fps", (unsigned long)fps);
        snprintf(sub, sizeof sub, "frames per second, over %lu s", (unsigned long)(span / 1000u));
        hb_sheet_row_static(pg.body, "Channel load", "frames per second, estimated airtime", b, HB_C_TXT2, false);
    }

    if (hb_detect_aps_dropped() > 0) {
        snprintf(b, sizeof(b), "%lu", (unsigned long)hb_detect_aps_dropped());
        hb_sheet_row_static(pg.body, "Table full", "addresses not counted", b, HB_C_WARN, false);
    }

    if (hb_finding_record_state()[0]) {
        const bool sealed = strstr(hb_finding_record_state(), "unsealed") == NULL;
        hb_sheet_row_static(pg.body, "Records", "findings written to the card",
                            hb_finding_record_state(), sealed ? HB_C_TXT2 : HB_C_WARN, false);
    }

    hb_sheet_row_static(pg.body, "Coverage", "this build hears 2.4 GHz only", "no 5 GHz", HB_C_TXT2, false);

    {
        const char *acts[2] = { hb_sheet_back_word(), hb_sheet_turn_word() };
        const uint32_t cols[2] = { HB_C_TXT2, HB_C_TXT2 };
        hb_sheet_footer_back(pg.page, W, foot_y, acts, cols, 2, df);
    }
}

static void poll_cb(lv_timer_t *t)
{
    (void)t;
    /* Q877: the findings that reached the ring since the last tick are written down here, on the UI thread. */
    hb_finding_record_drain();
    page_fill();
}

static lv_obj_t *view(lv_obj_t *parent)
{
    hb_ui_app_chrome_hide(true);
    hb_ui_declare_back_place("footer");
    s_parent = parent;
    page_fill();
    if (!s_poll) s_poll = lv_timer_create(poll_cb, 1000, NULL);
    return s_page;
}

static const hb_app_t APP = {
    .id = "neighbour", .name = "Neighbourhood", .summary = "What is around, and what is badly configured",
    .cat = HB_CAT_DEFENCE, .perms = 0, .icon = "wifi",
    .start = start_watch, .stop = stop_watch, .view = view,
};

hb_result_t hb_app_neighbour_register(void) { return hb_app_register(&APP); }
