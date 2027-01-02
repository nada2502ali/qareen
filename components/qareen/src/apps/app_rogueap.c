/* A2 ROGUE AP: the app. It takes the radio lease, feeds the detector from the callback, and draws what the detector
 * found - a second BSSID wearing a known name, or one BSSID answering for many names. It transmits nothing: the
 * launch declares no scope and the only effect it takes is HB_EFFECT_RADIO_RX.
 *
 * The page's rules, from docs/DESIGN/rogue-ap.md:
 *  - the verdict sits in the band above the body, because a verdict that scrolls is one a person can be looking past;
 *  - no verdict is drawn in DEGRADED - a detector that is not running has no opinion;
 *  - a window with no beacon in it is UNMEASURED with its duration, never "no rogue AP";
 *  - the 5 GHz sentence is on every screen, because it is true in all of them.
 */
#include "hb_apps.h"
#include "hb_detect.h"
#include "hb_findings.h"
#include "hb_finding_record.h"
#include "hb_sys.h"
#include "hb_hal.h"
#include "hb_log.h"
#include "hb_region.h"
#include "hb_screens.h"
#include "hb_ui.h"
#include <stdio.h>
#ifndef HB_HOST_BUILD
#include <esp_timer.h>
#endif
#include <string.h>

/* The window a beacon counts in, and the duration the UNMEASURED sentence names. 20 s matches the twin rules' own
 * window: a person who opens the app wants to know what is in the air now, not what was there when it booted. */
#define ROGUEAP_QUIET_S 20u

static lv_obj_t *s_page;
static lv_obj_t *s_parent;
static hb_lease_t s_lease;
static bool s_held, s_monitoring, s_refused;
static char s_refusal[96];
static lv_timer_t *s_poll;
static uint16_t s_chan;
static uint32_t s_beacons;      /* beacons fed this session: the difference between quiet and unmeasured */
static uint32_t s_first_ms;     /* when the first beacon arrived, 0 while none has */
static uint32_t s_last_ms;      /* the newest one */
static hb_finding_t s_out[8];

static uint32_t now_ms(void)
{
#ifdef HB_HOST_BUILD
    return 0;
#else
    return (uint32_t)(esp_timer_get_time() / 1000);
#endif
}

/* Runs in the Wi-Fi task: no allocation, no logging, no LVGL. The detector parses; this app only counts. */
static void frame_cb(const uint8_t *f, int len, int8_t rssi, uint8_t channel)
{
    if (len <= 0) return;
    const uint32_t t = now_ms();
    const size_t n = hb_detect_feed_raw(f, (size_t)len, rssi, channel, t, s_out, 8);
    for (size_t i = 0; i < n; i++) hb_findings_add(&s_out[i], t);
    /* Counted here rather than inferred from the findings: a beacon that produces no finding is still a beacon, and
     * "quiet" and "unmeasured" are different sentences. The frame's subtype is the detector's business, so the count
     * is every frame fed - the page calls it frames, not beacons, and says which. */
    if (s_beacons == 0) s_first_ms = t;
    s_last_ms = t;
    s_beacons++;
}

static hb_result_t watch_begin(void)
{
    if (s_monitoring) return HB_OK;
    hb_hal_radio_reclaim("rogueap", "a watch of this app ended without giving the radio back");
    const hb_result_t ar = hb_hal_radio_acquire("rogueap", HB_RADIO_MONITOR, HB_EFFECT_RADIO_RX, 0, &s_lease);
    if (ar != HB_OK) {
        char what[96];
        if (ar == HB_ERR_BUSY) snprintf(what, sizeof(what), "the radio, held by %s", hb_hal_radio_owner());
        else snprintf(what, sizeof(what), "%s", hb_hal_radio_refusal() ? hb_hal_radio_refusal() : hb_result_name(ar));
        /* No log here, and the reason is the harness's own rule: a frame whose app logs is a frame hiding
         * something. The refusal is already drawn in the band and the framework logs the gate's own line, so a
         * third copy in the log is a line that makes the frame unreadable, not one that helps a person. */
        s_refused = true;
        snprintf(s_refusal, sizeof s_refusal, "%s", what);
        return hb_app_refuse(what);
    }
    s_held = true;
    const hb_region_policy_t *pol = hb_region_policy(hb_region_current());
    s_chan = pol->chan_min;
    /* The detector's tables are not cleared here, for two reasons that point the same way. Clearing logs ("tables cleared, baseline
     * included"), and the harness refuses a frame whose app logs - measured, exit 6 on all five boards. And the
     * erase takes the baseline with it, which is the person's own data: check_records refuses a state-changing call
     * from a function that reaches no record path, and it is right - a watch that wipes what it was told to watch
     * for is not a watch. The detector's own windows age the findings out; the tables are not this app's to clear. */
    s_beacons = 0;
    s_first_ms = s_last_ms = 0;
    if (hb_hal_wifi_promiscuous("rogueap", true, frame_cb) != HB_OK) {
        s_refused = true;
        snprintf(s_refusal, sizeof s_refusal, "the monitor interface, which would not go into promiscuous mode");
        if (s_held) hb_hal_radio_give_back(&s_lease, &s_held, "rogueap");
        return hb_app_refuse(s_refusal);
    }
    if (hb_hal_wifi_set_channel("rogueap", s_chan) != HB_OK) {
        hb_hal_wifi_promiscuous("rogueap", false, NULL);
        s_refused = true;
        snprintf(s_refusal, sizeof s_refusal, "the receiver channel, which would not move");
        if (s_held) hb_hal_radio_give_back(&s_lease, &s_held, "rogueap");
        return hb_app_refuse(s_refusal);
    }
    s_refused = false;
    s_monitoring = true;
    return HB_OK;
}

/* Q364's lesson, carried from app-deauth: a start that returns void loses the refusal, and check_start_hooks
 * refuses a hook that does work and then returns HB_OK, because the framework cannot hear that the work failed. The
 * registered hook is one call and one result. */
static hb_result_t start_watch(void) { return watch_begin(); }

static void stop_watch(void)
{
    if (!s_monitoring) return;
    hb_hal_wifi_promiscuous("rogueap", false, NULL);
    if (s_held) hb_hal_radio_give_back(&s_lease, &s_held, "rogueap");
    s_monitoring = false;
}

/* The three states, in the order the page tests them: a refusal is a fact about the radio, a quiet window is a fact
 * about the air, and everything else is the detector's answer. */
typedef enum { RA_REFUSED = 0, RA_UNMEASURED, RA_LISTENING } ra_state_t;

static ra_state_t state_now(uint32_t t)
{
    if (s_refused || !s_monitoring) return RA_REFUSED;
    if (s_beacons == 0 || (t - s_last_ms) >= ROGUEAP_QUIET_S * 1000u) return RA_UNMEASURED;
    return RA_LISTENING;
}

static const char *state_name(ra_state_t s)
{
    return s == RA_REFUSED ? "DEGRADED" : s == RA_UNMEASURED ? "UNMEASURED" : "LISTENING";
}

/* Six bytes as the three groups a person reads off another screen. */
static void mac(char *out, size_t cap, const uint8_t a[6])
{
    snprintf(out, cap, "%02x:%02x:%02x", a[0], a[1], a[2]);
}

/* The sentence in the band. One reading of one state, so the band and the rows cannot disagree. */
static void sentence(uint32_t t, char *out, size_t cap)
{
    const ra_state_t st = state_now(t);
    if (st == RA_REFUSED) {
        snprintf(out, cap, "%s", s_refusal[0] ? s_refusal : "the radio, which this app is not holding");
        return;
    }
    if (st == RA_UNMEASURED) {
        const uint32_t quiet = s_beacons == 0 ? 0u : (t - s_last_ms) / 1000u;
        snprintf(out, cap, "no frame for %lu s on channel %u - not the same as no rogue AP",
                 (unsigned long)quiet, (unsigned)s_chan);
        return;
    }
    hb_finding_t f;
    if (hb_findings_latest(HB_RULE_TWIN_SEC, &f)) {
        char a[24];
        mac(a, sizeof a, f.bssid);
        snprintf(out, cap, "%s seen from %s, security differs from the network of that name", f.ssid, a);
        return;
    }
    if (hb_findings_latest(HB_RULE_TWIN_BSSID, &f)) {
        char a[24];
        mac(a, sizeof a, f.bssid);
        snprintf(out, cap, "%s seen from %s, a second address for that name", f.ssid, a);
        return;
    }
    if (hb_findings_latest(HB_RULE_TWIN_MANY_SSID, &f)) {
        char a[24];
        mac(a, sizeof a, f.bssid);
        snprintf(out, cap, "one address %s answering for %s", a, f.ssid);
        return;
    }
    snprintf(out, cap, "%lu frames heard on channel %u, no twin and no many-name address",
             (unsigned long)s_beacons, (unsigned)s_chan);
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

    const ra_state_t st = state_now(t);
    sentence(t, sent, sizeof sent);

    hb_sheet_page_reserve(hb_sheet_say_h());
    hb_sheet_page_t pg;
    hb_sheet_page_begin(&pg, s_parent, "QAREEN > DEFENSIVE > ROGUE AP", "ROGUE AP", state_name(st));
    s_page = pg.page;
    hb_sheet_say_note(sent);
    /* The verdict is drawn in the row the page reserved for it, which is what the design says the band is for: a
     * verdict that scrolls is one a person can be looking past. Q15 found this page reserving the row and drawing
     * nothing, so the sentence existed only in the stored text. */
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

    snprintf(b, sizeof(b), "%lu", (unsigned long)s_beacons);
    hb_sheet_row_static(pg.body, "Frames", "fed to the detector this session", b, HB_C_TXT2, false);

    {
        hb_finding_t f;
        if (hb_findings_latest(HB_RULE_TWIN_SEC, &f)) {
            char a[24];
            mac(a, sizeof a, f.bssid);
            snprintf(b, sizeof(b), "%s", a);
            hb_sheet_row_static(pg.body, "Twin", "same name, different security", b, HB_C_DANGER, false);
        } else if (hb_findings_latest(HB_RULE_TWIN_BSSID, &f)) {
            char a[24];
            mac(a, sizeof a, f.bssid);
            snprintf(b, sizeof(b), "%s", a);
            hb_sheet_row_static(pg.body, "Twin", "same name, second address", b, HB_C_WARN, false);
        } else {
            hb_sheet_row_static(pg.body, "Twin", "same name on two addresses", "none", HB_C_TXT2, false);
        }
    }

    {
        hb_finding_t f;
        if (hb_findings_latest(HB_RULE_TWIN_MANY_SSID, &f)) {
            char a[24];
            mac(a, sizeof a, f.bssid);
            snprintf(b, sizeof(b), "%s", a);
            hb_sheet_row_static(pg.body, "Many names", "one address answering for many", b, HB_C_DANGER, false);
        } else {
            hb_sheet_row_static(pg.body, "Many names", "one address answering for many", "none", HB_C_TXT2, false);
        }
    }

    {
        const size_t nb = hb_detect_baseline_count();
        if (nb == 0) hb_sheet_row_static(pg.body, "Baseline", "no network of yours is recorded", "off", HB_C_WARN, false);
        else snprintf(b, sizeof(b), "%u", (unsigned)nb),
             hb_sheet_row_static(pg.body, "Baseline", "networks you recorded", b, HB_C_TXT2, false);
    }

    /* The permanent sentence for this board, in every state, for the reason A1's page carries it: a person reading one
     * state must not have to read the others to know what the radio covers. */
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
    /* Rebuilt rather than patched: the state word, the sentence and the rows are one reading, and a page that updated
     * some of them could show a state beside another state's numbers. */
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
    .id = "rogueap", .name = "Rogue AP", .summary = "A second access point wearing a known name",
    .cat = HB_CAT_DEFENCE, .perms = 0, .icon = "shield",
    .start = start_watch, .stop = stop_watch, .view = view,
};

hb_result_t hb_app_rogueap_register(void) { return hb_app_register(&APP); }
