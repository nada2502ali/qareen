/* A3 FAKE AP STORM: the app. It takes the radio lease, feeds the detector from the callback, and draws what the
 * detector counted - how many addresses appeared in one window, and how many of them carry a locally administered
 * address. It transmits nothing: the launch declares no scope and the only effect it takes is HB_EFFECT_RADIO_RX.
 *
 * The page's rules, from docs/DESIGN/fake-ap-storm.md:
 *  - the verdict sits in the band above the body, because a verdict that scrolls is one a person can be looking past;
 *  - no verdict is drawn in DEGRADED - a detector that is not running has no opinion;
 *  - a window with no frame in it is UNMEASURED with its duration, never "no storm";
 *  - a dense neighbourhood of global addresses is DENSE and says so in those words, never storm;
 *  - the table-full count is on the page whenever it is not zero, because a count that stopped counting must say so;
 *  - the 5 GHz sentence is on every screen, because it is true in all of them.
 */
#include "hb_apps.h"
#include "hb_detect.h"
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

/* The window a frame counts in, and the duration the UNMEASURED sentence names. 20 s matches the twin and storm
 * rules' own window: a person who opens the app wants to know what is in the air now. */
#define STORM_QUIET_S 20u

static lv_obj_t *s_page;
static lv_obj_t *s_parent;
static hb_lease_t s_lease;
static bool s_held, s_monitoring, s_refused;
static char s_refusal[96];
static lv_timer_t *s_poll;
static uint16_t s_chan;
static uint32_t s_frames;       /* frames fed this session: the difference between quiet and unmeasured */
static uint32_t s_first_ms;
static uint32_t s_last_ms;
static hb_finding_t s_out[8];

static uint32_t now_ms(void)
{
#ifdef HB_HOST_BUILD
    return 0;
#else
    return (uint32_t)(esp_timer_get_time() / 1000);
#endif
}

/* Runs in the Wi-Fi task: no allocation, no logging, no LVGL. The detector parses and counts; this app only feeds. */
static void frame_cb(const uint8_t *f, int len, int8_t rssi, uint8_t channel)
{
    if (len <= 0) return;
    const uint32_t t = now_ms();
    const size_t n = hb_detect_feed_raw(f, (size_t)len, rssi, channel, t, s_out, 8);
    for (size_t i = 0; i < n; i++) hb_findings_add(&s_out[i], t);
    if (s_frames == 0) s_first_ms = t;
    s_last_ms = t;
    s_frames++;
}

static hb_result_t watch_begin(void)
{
    if (s_monitoring) return HB_OK;
    hb_hal_radio_reclaim("storm", "a watch of this app ended without giving the radio back");
    const hb_result_t ar = hb_hal_radio_acquire("storm", HB_RADIO_MONITOR, HB_EFFECT_RADIO_RX, 0, &s_lease);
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
    /* The detector's tables are not cleared here: clearing logs, and a frame whose app logs is a frame hiding
     * something; the windows age the counts out on their own. */
    s_frames = 0;
    s_first_ms = s_last_ms = 0;
    if (hb_hal_wifi_promiscuous("storm", true, frame_cb) != HB_OK) {
        s_refused = true;
        snprintf(s_refusal, sizeof s_refusal, "the monitor interface, which would not go into promiscuous mode");
        if (s_held) hb_hal_radio_give_back(&s_lease, &s_held, "storm");
        return hb_app_refuse(s_refusal);
    }
    if (hb_hal_wifi_set_channel("storm", s_chan) != HB_OK) {
        hb_hal_wifi_promiscuous("storm", false, NULL);
        s_refused = true;
        snprintf(s_refusal, sizeof s_refusal, "the receiver channel, which would not move");
        if (s_held) hb_hal_radio_give_back(&s_lease, &s_held, "storm");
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
    hb_hal_wifi_promiscuous("storm", false, NULL);
    if (s_held) hb_hal_radio_give_back(&s_lease, &s_held, "storm");
    s_monitoring = false;
}

/* The states, in the order the page tests them: a refusal is a fact about the radio, a quiet window is a fact about
 * the air, and the rest is the detector's answer - split, because a dense neighbourhood is not an attack tool. */
typedef enum { ST_REFUSED = 0, ST_UNMEASURED, ST_QUIET, ST_DENSE, ST_STORM } storm_state_t;

static storm_state_t state_now(uint32_t t, const hb_storm_t *c)
{
    if (s_refused || !s_monitoring) return ST_REFUSED;
    if (s_frames == 0 || (t - s_last_ms) >= STORM_QUIET_S * 1000u) return ST_UNMEASURED;
    if (c->new_bssids < 20u) return ST_QUIET;
    return (c->new_local * 2u >= c->new_bssids) ? ST_STORM : ST_DENSE;
}

static const char *state_name(storm_state_t s)
{
    switch (s) {
    case ST_REFUSED: return "DEGRADED";
    case ST_UNMEASURED: return "UNMEASURED";
    case ST_DENSE: return "DENSE";
    case ST_STORM: return "STORM";
    default: return "QUIET";
    }
}

/* The sentence in the band. One reading of one state, so the band and the rows cannot disagree. */
static void sentence(uint32_t t, const hb_storm_t *c, storm_state_t st, char *out, size_t cap)
{
    /* The window is the rule's own 15 s even before a frame has been counted, so the sentence never reads "0 s"
     * on a page that has simply not seen a beacon yet. */
    const uint32_t win_s = (c->window_ms ? c->window_ms : 15000u) / 1000u;
    if (st == ST_REFUSED) {
        snprintf(out, cap, "%s", s_refusal[0] ? s_refusal : "the radio, which this app is not holding");
        return;
    }
    if (st == ST_UNMEASURED) {
        const uint32_t quiet = s_frames == 0 ? 0u : (t - s_last_ms) / 1000u;
        snprintf(out, cap, "no frame for %lu s on channel %u - not the same as a quiet airspace",
                 (unsigned long)quiet, (unsigned)s_chan);
        return;
    }
    if (st == ST_STORM) {
        snprintf(out, cap, "%lu new addresses in %lu s, %lu local - a storm of made-up addresses",
                 (unsigned long)c->new_bssids, (unsigned long)win_s, (unsigned long)c->new_local);
        return;
    }
    if (st == ST_DENSE) {
        snprintf(out, cap, "%lu new addresses in %lu s, mostly global - unusually dense, not a storm",
                 (unsigned long)c->new_bssids, (unsigned long)win_s);
        return;
    }
    snprintf(out, cap, "%lu new addresses in %lu s, %lu local - no burst",
             (unsigned long)c->new_bssids, (unsigned long)win_s, (unsigned long)c->new_local);
}

static void page_fill(void)
{
    const int16_t W = (int16_t)lv_display_get_horizontal_resolution(NULL);
    const int16_t H = (int16_t)(lv_display_get_vertical_resolution(NULL) - HB_STRIP_H);
    const lv_font_t *df = hb_font_for_cell(7);
    const int16_t foot_h = (int16_t)hb_sheet_foot_h();
    const int16_t foot_y = (int16_t)(H - foot_h);
    const uint32_t t = now_ms();
    char b[64], sent[192];

    hb_storm_t c;
    memset(&c, 0, sizeof c);
    hb_detect_storm(&c);
    const storm_state_t st = state_now(t, &c);
    sentence(t, &c, st, sent, sizeof sent);

    hb_sheet_page_reserve(hb_sheet_say_h());
    hb_sheet_page_t pg;
    hb_sheet_page_begin(&pg, s_parent, "QAREEN > DEFENSIVE > FAKE AP STORM", "FAKE AP STORM", state_name(st));
    s_page = pg.page;
    hb_sheet_say_note(sent);
    /* The verdict is drawn in the row the page reserved for it: a verdict that scrolls is one a person can be
     * looking past. */
    {
        const int16_t band_h = (int16_t)hb_sheet_say_h();
        lv_obj_t *bl = hb_label(pg.page, sent, st == ST_STORM ? HB_C_DANGER : HB_C_WARN, hb_font_for_cell(5));
        lv_label_set_long_mode(bl, LV_LABEL_LONG_WRAP);
        lv_obj_set_pos(bl, 5, (lv_coord_t)(pg.body_y - band_h));
        lv_obj_set_size(bl, (lv_coord_t)(W - 10), band_h);
        lv_obj_set_style_pad_left(bl, 2, 0);
        lv_obj_set_style_pad_top(bl, 1, 0);
    }

    snprintf(b, sizeof(b), "%u", (unsigned)s_chan);
    hb_sheet_row_static(pg.body, "Channel", "the receiver's, not a sweep", b, HB_C_TXT2, false);

    snprintf(b, sizeof(b), "%lu", (unsigned long)c.new_bssids);
    hb_sheet_row_static(pg.body, "New addresses", "first seen in the window", b, HB_C_TXT, false);

    snprintf(b, sizeof(b), "%lu", (unsigned long)s_frames);
    hb_sheet_row_static(pg.body, "Frames", "fed to the detector this session", b, HB_C_TXT2, false);

    /* The ratio and its count, never one address accused: a mesh node or a hotspot uses a local address too. */
    snprintf(b, sizeof(b), "%u%% of %lu", (unsigned)c.local_ratio, (unsigned long)c.new_bssids);
    hb_sheet_row_static(pg.body, "Local", "made-up addresses, not a manufacturer's",
                        b, c.local_ratio >= 50u ? HB_C_WARN : HB_C_TXT2, false);

    snprintf(b, sizeof(b), "%lu s", (unsigned long)((c.window_ms ? c.window_ms : 15000u) / 1000u));
    hb_sheet_row_static(pg.body, "Window", "one window, one count", b, HB_C_TXT2, false);

    /* Only drawn when it is not zero: a table that filled is a count that stopped counting, and the page says so
     * rather than showing a number that quietly undercounts. */
    if (c.dropped > 0) {
        snprintf(b, sizeof(b), "%lu", (unsigned long)c.dropped);
        hb_sheet_row_static(pg.body, "Table full", "addresses not counted", b, HB_C_WARN, false);
    }

    /* Q877: what the record says about itself. Drawn only once a finding has been written, because before that there
     * is nothing to describe - and the unsealed case is the device's own, not a page's opinion. */
    if (hb_finding_record_state()[0]) {
        const bool sealed = strstr(hb_finding_record_state(), "unsealed") == NULL;
        /* The waiting count is the cap's own report: a bound that is reached is said out loud rather than looking like
         * a write that happened. */
        char rec[96];
        const size_t waiting = hb_finding_record_pending();
        if (waiting) snprintf(rec, sizeof rec, "%s, %u waiting", hb_finding_record_state(), (unsigned)waiting);
        else snprintf(rec, sizeof rec, "%s", hb_finding_record_state());
        hb_sheet_row_static(pg.body, "Records", "findings written to the card",
                            rec, sealed ? HB_C_TXT2 : HB_C_WARN, false);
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
    /* Q877: the findings that reached the ring since the last tick are written down here, on the UI thread.
     * The radio callback cannot do it - a flash write there stalls the receiver - and this is the thread that
     * already has the tick. */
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
    .id = "storm", .name = "Fake AP Storm", .summary = "The Wi-Fi list full of names nobody owns",
    .cat = HB_CAT_DEFENCE, .perms = 0, .icon = "shield",
    .start = start_watch, .stop = stop_watch, .view = view,
};

hb_result_t hb_app_storm_register(void) { return hb_app_register(&APP); }
