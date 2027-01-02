/* A7 SURVEILLANCE WATCH: the app. It reads what the room is broadcasting and says which of it is a camera's signature,
 * with the evidence for each claim.
 *
 * The page's rules, from docs/DESIGN/surveillance-watch.md:
 *  - the count comes first, because "2 High, 1 Low in 40 s" is the measurement and the rows are its detail;
 *  - every row carries its tier and the sentence the tier rests on, because a false positive here is an accusation about
 *    someone's room;
 *  - the table's date and size sit beside the count: a table that cannot say when it was written is a table whose misses
 *    cannot be explained;
 *  - the coverage line is on every state, and it names the optical check as the thing that answers the question this
 *    page cannot;
 *  - it transmits nothing and joins nothing: the only effect is HB_EFFECT_RADIO_RX.
 */
#include "hb_apps.h"
#include "hb_detect.h"
#include "hb_surv.h"
#include "hb_findings.h"
#include "hb_hal.h"
#include "hb_region.h"
#include "hb_screens.h"
#include "hb_ui.h"
#include <stdio.h>
#include <string.h>
#ifndef HB_HOST_BUILD
#include <esp_timer.h>
#endif

#define SURV_ROWS 5
#define SURV_QUIET_S 20u
#define SURV_APS 32

typedef struct {
    char vendor[24];
    char evidence[64];
    char ssid[24];
    hb_conf_t tier;
    int16_t rssi;
    uint8_t bssid[6];
} hit_t;

static lv_obj_t *s_page, *s_parent;
static hb_lease_t s_lease;
static bool s_held, s_monitoring, s_refused;
static char s_refusal[96];
static lv_timer_t *s_poll;
static uint16_t s_chan;
static uint32_t s_frames, s_first_ms, s_last_ms;
static hit_t s_hits[SURV_ROWS];
static size_t s_nhits, s_high, s_medium, s_low, s_more;
/* The addresses already recorded, so a High hit writes one finding and not one per frame. */
static uint8_t s_recorded[8][6];
static size_t s_nrecorded;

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

static bool already_recorded(const uint8_t bssid[6])
{
    for (size_t i = 0; i < s_nrecorded; i++)
        if (memcmp(s_recorded[i], bssid, 6) == 0) return true;
    return false;
}

/* One scan of the detector's table, turned into the rows the page draws. The record is written here, once per address,
 * for a High-tier hit only: a Medium row is a suspicion and the chain is for what the device is prepared to stand
 * behind. */
static void build_hits(void)
{
    static hb_ap_t aps[SURV_APS];
    const size_t n = hb_detect_aps(aps, SURV_APS);
    s_nhits = s_high = s_medium = s_low = s_more = 0;
    for (size_t i = 0; i < n; i++) {
        const hb_surv_row_t *r = hb_surv_by_addr(aps[i].bssid);
        hb_surv_row_t byname;
        if (!r && aps[i].named && hb_surv_by_ssid(aps[i].ssid, &byname)) r = &byname;
        if (!r) continue;
        if (r->tier == HB_CONF_HIGH) s_high++;
        else if (r->tier == HB_CONF_MEDIUM) s_medium++;
        else s_low++;
        if (s_nhits >= SURV_ROWS) { s_more++; continue; }
        hit_t *h = &s_hits[s_nhits++];
        snprintf(h->vendor, sizeof h->vendor, "%.23s", r->vendor);
        snprintf(h->evidence, sizeof h->evidence, "%.63s", r->evidence);
        snprintf(h->ssid, sizeof h->ssid, "%.23s", aps[i].named ? aps[i].ssid : "");
        h->tier = r->tier;
        h->rssi = aps[i].rssi;
        memcpy(h->bssid, aps[i].bssid, 6);

        if (r->tier == HB_CONF_HIGH && !already_recorded(h->bssid) && s_nrecorded < 8) {
            hb_finding_t f;
            memset(&f, 0, sizeof f);
            f.rule = HB_RULE_SURVEILLANCE;
            f.sev = HB_SEV_ALERT;
            f.conf = HB_CONF_HIGH;
            f.count = aps[i].frames;
            f.window_ms = (s_last_ms > s_first_ms) ? (s_last_ms - s_first_ms) : 0;
            f.chan = aps[i].chan;
            f.radio = 1;
            memcpy(f.bssid, h->bssid, 6);
            (void)hb_findings_add(&f, now_ms());
            memcpy(s_recorded[s_nrecorded++], h->bssid, 6);
        }
    }
}

static hb_result_t begin_watch(void)
{
    if (s_monitoring) return HB_OK;
    hb_hal_radio_reclaim("surv", "a watch of this app ended without giving the radio back");
    const hb_result_t ar = hb_hal_radio_acquire("surv", HB_RADIO_MONITOR, HB_EFFECT_RADIO_RX, 0, &s_lease);
    if (ar != HB_OK) {
        char what[96];
        if (ar == HB_ERR_BUSY) snprintf(what, sizeof(what), "the radio, held by %s", hb_hal_radio_owner());
        else snprintf(what, sizeof(what), "%s", hb_hal_radio_refusal() ? hb_hal_radio_refusal() : hb_result_name(ar));
        s_refused = true;
        snprintf(s_refusal, sizeof s_refusal, "%s", what);
        return HB_OK;   /* the page draws the refusal in its band; a refusal is not a start failure */
    }
    s_held = true;
    const hb_region_policy_t *pol = hb_region_policy(hb_region_current());
    s_chan = pol->chan_min;
    s_frames = 0;
    s_first_ms = s_last_ms = 0;
    s_nrecorded = 0;
    memset(s_recorded, 0, sizeof s_recorded);
    /* The detector's table is the device's, not this page's: clearing it would take the neighbourhood page's inventory
     * away mid-watch, and it logs a line the frame gate rightly refuses as a frame hiding something. The page reports
     * its own span and its own frame count instead, which is the measurement it actually made. */
    if (hb_hal_wifi_promiscuous("surv", true, frame_cb) != HB_OK) {
        s_refused = true;
        snprintf(s_refusal, sizeof s_refusal, "the monitor interface, which would not go into promiscuous mode");
        if (s_held) hb_hal_radio_give_back(&s_lease, &s_held, "surv");
        return HB_OK;
    }
    if (hb_hal_wifi_set_channel("surv", s_chan) != HB_OK) {
        hb_hal_wifi_promiscuous("surv", false, NULL);
        s_refused = true;
        snprintf(s_refusal, sizeof s_refusal, "the receiver channel, which would not move");
        if (s_held) hb_hal_radio_give_back(&s_lease, &s_held, "surv");
        return HB_OK;
    }
    s_refused = false;
    s_monitoring = true;
    return HB_OK;
}

static hb_result_t start(void) { return begin_watch(); }

static void stop(void)
{
    if (!s_monitoring) return;
    hb_hal_wifi_promiscuous("surv", false, NULL);
    if (s_held) hb_hal_radio_give_back(&s_lease, &s_held, "surv");
    s_monitoring = false;
}

typedef enum { SV_REFUSED = 0, SV_UNMEASURED, SV_HITS } sv_state_t;

static sv_state_t state_now(uint32_t t)
{
    if (s_refused || !s_monitoring) return SV_REFUSED;
    if (s_frames == 0 || (t - s_last_ms) >= SURV_QUIET_S * 1000u) return SV_UNMEASURED;
    return SV_HITS;
}

static const char *state_name(sv_state_t s)
{
    return s == SV_REFUSED ? "DEGRADED" : s == SV_UNMEASURED ? "UNMEASURED" : (s_high ? "ALERT" : "WATCHING");
}

static void span_words(uint32_t ms, char *out, size_t cap)
{
    const unsigned long s = (unsigned long)(ms / 1000u);
    if (s < 60) snprintf(out, cap, "%lu s", s);
    else snprintf(out, cap, "%lu min", s / 60u);
}

/* The page's one sentence: the counts, the span, and what they are counts of. */
static void sentence(sv_state_t st, char *out, size_t cap)
{
    if (st == SV_REFUSED) {
        snprintf(out, cap, "%s", s_refusal[0] ? s_refusal : "the radio, which this page could not take");
        return;
    }
    char span[16];
    span_words(s_last_ms > s_first_ms ? s_last_ms - s_first_ms : 0, span, sizeof span);
    if (st == SV_UNMEASURED) {
        /* Zero frames has no span to report: the span is the distance between the first frame and the last, and with no
         * frames it read "in 0 s", which says the sweep lasted no time rather than that nothing arrived in it. The
         * unmeasured frame is where that shows - the sentence is the whole reason that state exists - so the zero case
         * says what it heard in words instead of dividing nothing by nothing. */
        if (s_frames == 0) {
            snprintf(out, cap, "heard no frame at all, no camera signature yet - not the same as no camera");
        } else {
            snprintf(out, cap, "heard %u frame(s) in %s, no camera signature yet - not the same as no camera",
                     (unsigned)s_frames, span);
        }
        return;
    }
    if (!s_nhits && !s_more) {
        snprintf(out, cap, "heard %u frame(s) in %s, no camera signature among them", (unsigned)s_frames, span);
        return;
    }
    snprintf(out, cap, "%u High, %u Medium, %u Low in %s", (unsigned)s_high, (unsigned)s_medium, (unsigned)s_low, span);
}

static void page_fill(void)
{
    const int16_t W = (int16_t)lv_display_get_horizontal_resolution(NULL);
    const int16_t H = (int16_t)(lv_display_get_vertical_resolution(NULL) - HB_STRIP_H);
    const lv_font_t *df = hb_font_for_cell(7);
    const int16_t foot_h = (int16_t)hb_sheet_foot_h();
    const int16_t foot_y = (int16_t)(H - foot_h);
    char sent[192], sub[96], val[24];
    const uint32_t t = now_ms();
    build_hits();
    const sv_state_t st = state_now(t);
    sentence(st, sent, sizeof sent);

    hb_sheet_page_reserve(hb_sheet_say_h());
    hb_sheet_page_t pg;
    hb_sheet_page_begin(&pg, s_parent, "QAREEN > DEFENCE > SURVEILLANCE", "SURVEILLANCE", state_name(st));
    s_page = pg.page;
    hb_sheet_say_note(sent);
    {
        const int16_t band_h = (int16_t)hb_sheet_say_h();
        lv_obj_t *bl = hb_label(pg.page, sent, s_high ? HB_C_WARN : HB_C_TXT2, hb_font_for_cell(5));
        lv_label_set_long_mode(bl, LV_LABEL_LONG_WRAP);
        lv_obj_set_pos(bl, 5, (lv_coord_t)(pg.body_y - band_h));
        lv_obj_set_size(bl, (lv_coord_t)(W - 10), band_h);
        lv_obj_set_style_pad_left(bl, 2, 0);
        lv_obj_set_style_pad_top(bl, 1, 0);
    }

    for (size_t i = 0; i < s_nhits; i++) {
        snprintf(sub, sizeof sub, "%s, %d dBm", s_hits[i].evidence, (int)s_hits[i].rssi);
        snprintf(val, sizeof val, "%s", hb_surv_tier_name(s_hits[i].tier));
        hb_sheet_row_static(pg.body, s_hits[i].vendor, sub, val,
                            s_hits[i].tier == HB_CONF_HIGH ? HB_C_WARN : HB_C_TXT2, false);
    }
    if (s_more) {
        snprintf(val, sizeof val, "%u more", (unsigned)s_more);
        hb_sheet_row_static(pg.body, "Not shown", "the table holds what a body holds", val, HB_C_WARN, false);
    }
    if (!s_nhits && !s_more) {
        hb_sheet_row_static(pg.body, "Signatures", "camera, ALPR and body-camera prefixes", "none yet", HB_C_TXT2, false);
    }
    {
        char tbl[48];
        snprintf(tbl, sizeof tbl, "%s, %u prefixes", HB_SURV_TABLE_DATE, (unsigned)hb_surv_count());
        hb_sheet_row_static(pg.body, "Table", tbl, "dated", HB_C_TXT2, false);
    }
    hb_sheet_row_static(pg.body, "Coverage", "signatures only; asleep cameras unseen",
                        "no optical", HB_C_TXT2, false);

    {
        const char *acts[1] = { hb_sheet_back_word() };
        const uint32_t cols[1] = { HB_C_TXT2 };
        hb_sheet_footer_back(pg.page, W, foot_y, acts, cols, 1, df);
    }
}

static void poll_cb(lv_timer_t *t)
{
    (void)t;
    page_fill();
}

static lv_obj_t *view(lv_obj_t *parent)
{
    hb_ui_app_chrome_hide(true);
    hb_ui_declare_back_place("footer");
    s_parent = parent;
    page_fill();
    if (!s_poll) s_poll = lv_timer_create(poll_cb, 400, NULL);
    return s_page;
}

static const hb_app_t APP = {
    .id = "surv", .name = "Surveillance", .summary = "Is this room watching me",
    .cat = HB_CAT_DEFENCE, .perms = 0, .icon = "eye",
    .start = start, .stop = stop, .view = view,
};

hb_result_t hb_app_surv_register(void) { return hb_app_register(&APP); }
