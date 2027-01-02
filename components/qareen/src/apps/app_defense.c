#include "hb_apps.h"
#include "hb_claim.h"
#include "hb_hal.h"
#include "hb_effect_id.h"
#include "hb_log.h"
#include "hb_rsn.h"
#include "hb_region.h"
#include "hb_detect.h"
#include "hb_findings.h"
#include "hb_screens.h"
#include "hb_ui.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef HB_HOST_BUILD
#include "esp_timer.h"
#endif

// The receive-only caveat, in the list rather than beside it: it is nine lines on a
/* A13: the sweep's dwell, in one place. The page's note says "400 ms each" and the hop timer said 600,
 * so the sentence a person reads about the sweep was not the sweep. Both come from this number now, and
 * the gate `defense-dwell` reads the note's own words and compares them with it.
 *
 * This is a detection parameter that happens to be drawn as copy, not copy that happens to be drawn as a
 * detection parameter. How long the receiver sits on a channel decides what it catches, so when a module
 * has a reason to want a different dwell - the deauth and tracker work, or anything the research list
 * brings - the number moves for that reason and the sentence moves with it. An approved sentence must not
 * pin a detection parameter. */
#define DEFENSE_HOP_MS 400

// 170 px board, and the rows and the button need the room it was taking.
#define DEFENSE_NOTE \
    "Receive only: these are the frames this radio can hear. It cannot see a network " \
    "it is out of range of, and it transmits nothing. One sweep is every channel the " \
    "region allows, 400 ms each, so a 1 s burst is heard on only part of a sweep. " \
    "Loss inside the radio itself cannot be measured from here; only our own drops are."

#define MAX_SSID 10
#define MAX_BSS 8

// Stations are counted from what the radio hears: a transmitter address seen in a
// data frame is a device using that BSS, not an association table. The screen says
// so, because "clients" would overstate what a passive listener can know.
typedef struct { uint8_t bssid[6]; uint8_t n; } bss_seen_t;
static bss_seen_t s_bss[MAX_BSS];
static volatile int s_nbss;
static volatile uint32_t s_deauth, s_beacon, s_probe, s_frames, s_twin;
static volatile uint8_t s_channel;
static volatile uint32_t s_hop_errors;
static volatile uint8_t s_pmf_capable, s_pmf_required, s_sae;
static uint32_t s_seen_at_poll;
static uint8_t s_idle_polls;
static char s_ssid[MAX_SSID][33];
static uint8_t s_bssid[MAX_SSID][6];
static volatile int s_nssid;
static bool s_monitoring;
/* Q407: the monitor's hold is a lease. The name is for the log. */
static hb_lease_t s_lease;
static bool s_held;
static lv_obj_t *s_list;
static lv_timer_t *s_poll;

// The clock the rules window on: monotonic milliseconds, the same unit the host
// vectors use. On the host build there is no esp_timer, and the vectors drive the
// engine directly, so a zero is honest rather than a fake time.
static uint32_t now_ms(void)
{
#ifdef HB_HOST_BUILD
    return 0;
#else
    return (uint32_t)(esp_timer_get_time() / 1000);
#endif
}

// Runs in the Wi-Fi task: counters and fixed buffers only, no allocation,
// no logging, no LVGL.
static void frame_cb(const uint8_t *f, int len, int8_t rssi, uint8_t channel)
{
    (void)rssi;
    if (len < 24) return;
    s_frames++;
    uint16_t fc = (uint16_t)(f[0] | (f[1] << 8));
    uint8_t type = (fc >> 2) & 3, sub = (fc >> 4) & 0xF;
    if (type == 2 && len >= 24 && !(fc & 0x0100)) {
        // Data frame, not ToDS: address 3 is the BSS. With ToDS set it is the
        // destination, and counting it as a BSS invents networks that are not there.
        const uint8_t *bss = f + 16;
        const uint8_t *tx = f + 10;
        for (int k = 0; k < s_nbss; k++) {
            if (memcmp(s_bss[k].bssid, bss, 6) == 0) {
                if (s_bss[k].n < 255) s_bss[k].n++;
                return;
            }
        }
        if (s_nbss < MAX_BSS) {
            memcpy(s_bss[s_nbss].bssid, bss, 6);
            s_bss[s_nbss].n = 1;
            s_nbss++;
        }
        (void)tx;
        return;
    }
    if (type != 0) return;

    if (sub == 12 || sub == 10) { s_deauth++; }            // deauth / disassoc
    else if (sub == 8 && len >= 38) { s_beacon++; }        // beacon
    else if (sub == 4) { s_probe++; }                      // probe request: the flood rule's input
    else return;

    /* The rules are the engine's, not this file's. It parses the same frame the
     * app just counted and answers with findings, so the verdict on screen comes
     * from the code the host suite tests (Q14). Counting frames is not a rule and
     * stays here; deciding that two BSSIDs carrying one SSID is a twin is. */
    {
        /* Q418 closed: every finding the engine produces is stored, and none is filtered here. This used to keep four rules
         * and drop the rest at the call site, so five of the seven rules could fire on a real network and the page
         * would say nothing - a heading that says the device detects, over a count that had already decided what
         * counts. The store keeps a bounded ring of the full findings and an exact count per rule. */
        hb_finding_t found[HB_RULE_COUNT];
        /* QAR-H07: probe requests used to return above this point, so the probe-flood rule existed and no frame could
         * ever feed it. The channel is the frame's own, not the zero every finding used to carry. */
        const size_t nf = hb_detect_feed_raw(f, (size_t)len, rssi, channel, now_ms(),
                                             found, sizeof found / sizeof found[0]);
        for (size_t k = 0; k < nf; k++) {
            hb_findings_add(&found[k], now_ms());
            if (found[k].rule == HB_RULE_TWIN_BSSID || found[k].rule == HB_RULE_TWIN_SEC ||
                found[k].rule == HB_RULE_TWIN_BASELINE || found[k].rule == HB_RULE_OPEN_DOWNGRADE)
                s_twin++;
        }
    }
    if (sub != 8) return;

    const uint8_t *bssid = f + 16;
    bool seen_ssid = false;
    int i = 36;
    while (i + 1 < len) {
        uint8_t id = f[i], l = f[i + 1];
        if (i + 2 + l > len) break;
        if (id == 0 && l > 0 && l <= 32 && !seen_ssid) {
            seen_ssid = true;
            char name[33];
            memcpy(name, &f[i + 2], l);
            name[l] = 0;
            int found = -1;
            for (int k = 0; k < s_nssid; k++)
                if (strcmp(s_ssid[k], name) == 0) { found = k; break; }
            if (found >= 0) {
                // The twin verdict is the engine's (above); this list only names
                // the networks the radio has heard.
            } else if (s_nssid < MAX_SSID) {
                strncpy(s_ssid[s_nssid], name, 32);
                s_ssid[s_nssid][32] = 0;
                memcpy(s_bssid[s_nssid], bssid, 6);
                s_nssid++;
            }
        } else if (id == 48) {
            // The RSN element follows the SSID, so the walk continues instead of
            // returning at the name. On a PMF-required network a forged deauth is
            // dropped before this radio can count it, and the screen says so.
            hb_rsn_info_t r;
            if (hb_rsn_parse(&f[i + 2], l, &r)) {
                if (r.pmf_capable) s_pmf_capable = 1;
                if (r.pmf_required) s_pmf_required = 1;
                if (r.sae) s_sae = 1;
            }
        }
        i += 2 + l;
    }
}

/* Q364 closed: this returned void, so the radio refusal died here and the manager set RUNNING over it: the app list
 * said defense was running, the page was drawn, and no frame was ever seen. It returns the result now. */
static hb_result_t start_monitor(void)
{
    if (s_monitoring) return HB_OK;
    /* The arbiter's way back: a lease in this app's name before this start asked for one belongs to a run that is
     * over, and leaving it would make the next acquire nest a slot on top of it. */
    hb_hal_radio_reclaim("defense", "a monitor run of this app ended without giving the radio back");
    const hb_result_t ar = hb_hal_radio_acquire("defense", HB_RADIO_MONITOR, HB_EFFECT_RADIO_RX, 0, &s_lease);
    if (ar != HB_OK) {
        /* Q777: every failure was reported as "the radio, held by <nobody>" - a gate refusal has no holder, so the page
         * accused an owner that did not exist and dropped the reason the gate had given. Busy names the holder;
         * anything else says what the gate decided, in the gate's words. */
        char what[96];
        if (ar == HB_ERR_BUSY) snprintf(what, sizeof(what), "the radio, held by %s", hb_hal_radio_owner());
        else snprintf(what, sizeof(what), "%s", hb_hal_radio_refusal() ? hb_hal_radio_refusal() : hb_result_name(ar));
        HB_LOGW("defense", "%s", what);
        /* UI-COPY-01: a gate refusal is not a resource refusal. This returned HB_ERR_RESOURCE for both, so a page that
         * explains the result explained "something else is using it" when the truth was that the device would not
         * check its own image. Busy keeps the resource code and the holder's name; anything else returns the code the
         * gate gave, and the page's sentence follows from it. */
        if (ar == HB_ERR_BUSY) return hb_app_refuse(what);
        (void)hb_app_refuse(what);
        return ar;
    }
    s_deauth = s_beacon = s_probe = s_frames = s_twin = 0;
    s_channel = 0;
    s_hop_errors = 0;
    hb_findings_reset();
    s_pmf_capable = s_pmf_required = s_sae = 0;
    s_nssid = 0;
    s_nbss = 0;
    s_seen_at_poll = 0;
    s_idle_polls = 0;
    s_held = true;
    if (hb_hal_wifi_promiscuous("defense", true, frame_cb) != HB_OK) {
        if (s_held) hb_hal_radio_give_back(&s_lease, &s_held, "defense");
        return hb_app_refuse("the monitor interface, which would not go into promiscuous mode");
    }
    /* The sweep starts here, on the band's first channel. A monitor that cannot move the receiver is not sweeping, and
     * refusing is better than a page that describes a sweep while hearing one channel. */
    {
        const hb_region_policy_t *pol = hb_region_policy(hb_region_current());
        if (hb_hal_wifi_set_channel("defense", pol->chan_min) != HB_OK) {
            hb_hal_wifi_promiscuous("defense", false, NULL);
            if (s_held) hb_hal_radio_give_back(&s_lease, &s_held, "defense");
            return hb_app_refuse("the receiver channel, which would not move");
        }
        s_channel = pol->chan_min;
    }
    s_monitoring = true;
    HB_LOGI("defense", "passive monitor started, sweeping %u channels (%s)",
            (unsigned)hb_region_channel_count(hb_region_current()),
            hb_region_policy(hb_region_current())->name);
    return HB_OK;
}

static void stop_monitor(void)
{
    if (!s_monitoring) return;
    hb_hal_wifi_promiscuous("defense", false, NULL);
    if (s_held) hb_hal_radio_give_back(&s_lease, &s_held, "defense");
    s_monitoring = false;
    s_channel = 0;
}

/* The sweep the note describes. The band is the region's, not a literal: on the fail-closed default the allowed set is
 * narrower than thirteen, and a hop that counts a fixed width spends dwells where this design may not sit.
 *
 * N5: this paragraph used to say a hop that fails is counted and the sweep moves on. It does not move on. hop_result()
 * below keeps the page's channel equal to the radio's, so after a refused hop the next tick computes the same next
 * channel from the same s_channel and asks the radio for it again. What that costs, said plainly because a reader has
 * to be able to weigh it: a channel the radio will not take holds the sweep for as long as it lasts, and the page still
 * says it is monitoring. That is the price of A14's decision - a page naming a channel the radio refused is a page
 * drawing every row, severity and record about the wrong one - and the way out is a sweep cursor of its own, kept
 * apart from the channel the page reports. */
/* A14: a hop that failed still moved the page's channel, so the app's model of where the radio sits drifted
 * from the radio - the page named a channel the radio had refused to take, and every later row, severity and
 * record was drawn about the wrong one. The decision is one function so the harness can drive either answer:
 * the channel advances when the radio took it and does not when it did not, and the failure is counted. */
static void hop_result(uint8_t next, bool ok)
{
    if (ok) s_channel = next;
    else s_hop_errors++;
}

static void hop_channel(void)
{
    if (!s_monitoring) return;
    const uint8_t next = hb_region_next_channel(hb_region_current(), s_channel);
    hop_result(next, hb_hal_wifi_set_channel("defense", next) == HB_OK);
}

/* Q616: the list this page draws into must not outlive the list. The poll timer fires every DEFENSE_HOP_MS and refresh()
 * guards on a NULL s_list, not a freed one - a press that rebuilds the page frees the list, and the next poll wrote
 * through the stale pointer (a crash the driven probe found on the defense page, and the same shape on device). */
static void list_deleted_cb(lv_event_t *e)
{
    if (lv_event_get_target(e) == s_list) s_list = NULL;
}

#ifdef HB_HOST_BUILD
/* N8: the caller, not the helper. This used to hand hop_result() an answer, so the check that names the hop never ran
 * hop_channel() - the line that asks the radio and acts on what it said - and a regression in that wiring passed it.
 * The answer comes from the radio now, through the HAL's own rules: with the capture held by this app a hop is taken,
 * and with the capture held by another app hb_hal_wifi_set_channel answers busy, which is the state a device reaches
 * when another page owns the receiver. `start` is the channel the page was showing before the hop. */
int hb_app_defense_hop_test(int start, int refuse)
{
    const char *holder = refuse ? "someone-else" : "defense";
    s_monitoring = true;
    s_channel = (uint8_t)start;
    s_hop_errors = 0;
    hb_hal_wifi_promiscuous(holder, true, NULL);
    hop_channel();
    hb_hal_wifi_promiscuous(holder, false, NULL);
    const int out = (int)s_channel;
    s_monitoring = false;
    return out;
}

/* The channel the sweep would move to next, so the check can name the target it expects rather than only "different".
 * This asks the region, which is an input to the hop and not the decision under test. */
unsigned hb_app_defense_hop_next_test(int start)
{
    return (unsigned)hb_region_next_channel(hb_region_current(), (uint8_t)start);
}

unsigned hb_app_defense_hop_errors_test(void) { return (unsigned)s_hop_errors; }
#endif

/* The page's two primitives, in the sheet's shapes. Same arguments as the ones they replace, so the twenty call sites
 * below are the same statements: a row is name and value, and a note is a wrapped line under them. */
static lv_obj_t *drow(lv_obj_t *body, const char *t, const char *v, uint32_t col)
{
    return hb_sheet_row(body, t, NULL, v, col, false);
}

static void dnote(lv_obj_t *body, const char *t, uint32_t col)
{
    lv_obj_t *w = hb_label(body, t, col, hb_font_for_cell(5));
    lv_label_set_long_mode(w, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(w, lv_pct(100));
    lv_obj_set_style_pad_left(w, 2, 0);
    lv_obj_set_style_pad_bottom(w, 2, 0);
}

static void refresh(void)
{
#ifdef HB_HOST_BUILD
    /* Q397: a state the harness cannot produce is a branch no frame draws. This is the fixture that lets the
     * caveat be rendered; it is a fixture and is labelled as one, and it says nothing about whether the state is
     * reachable on a device. */
    if (getenv("HB_FAKE_DEAUTH")) { s_deauth = (uint32_t)atoi(getenv("HB_FAKE_DEAUTH")); s_frames = 120; s_monitoring = true; }
#endif
    if (!s_list) return;
    lv_obj_clean(s_list);
    // Re-added on every rebuild: the caveat is part of the list, not decoration.
    dnote(s_list, DEFENSE_NOTE, HB_C_TXT2);
    char b[40];
    // Liveness before anything else: a monitor that has heard nothing is not a
    // quiet network, it is an unproven one, and it must not look healthy.
    uint32_t f_now = s_frames;
    if (s_monitoring) {
        if (f_now == s_seen_at_poll) { if (s_idle_polls < 255) s_idle_polls++; }
        else s_idle_polls = 0;
        s_seen_at_poll = f_now;
    } else {
        s_idle_polls = 0;
    }
    if (!s_monitoring) snprintf(b, sizeof(b), "stopped");
    else if (s_idle_polls >= 2) snprintf(b, sizeof(b), "MONITORING, NO FRAMES");
    else snprintf(b, sizeof(b), "MONITORING");
    drow(s_list, "State", b, !s_monitoring ? HB_C_DISABLED : (s_idle_polls >= 2 ? HB_C_WARN : HB_C_OK));
    if (s_monitoring) {
        snprintf(b, sizeof(b), "%u of %u%s", (unsigned)hb_hal_wifi_channel(),
                 (unsigned)hb_region_channel_count(hb_region_current()),
                 s_hop_errors ? " (hop errors)" : "");
        drow(s_list, "Channel", b, s_hop_errors ? HB_C_WARN : HB_C_TXT);
    }
    // Frames and our own drops on one row: the count is only worth reading next
    // to what this callback threw away to keep it.
    uint32_t cap_frames = 0, cap_drops = 0;
    hb_hal_wifi_capture_stats(&cap_frames, &cap_drops);
    snprintf(b, sizeof(b), "%lu  (%lu dropped)", (unsigned long)s_frames, (unsigned long)cap_drops);
    drow(s_list, "Frames seen", b, cap_drops ? HB_C_WARN : HB_C_TXT);
    snprintf(b, sizeof(b), "%lu", (unsigned long)s_beacon);
    drow(s_list, "Beacons", b, HB_C_TXT);
    snprintf(b, sizeof(b), "%lu", (unsigned long)s_deauth);
    drow(s_list, "Deauth / disassoc", b, s_deauth ? HB_C_DANGER : HB_C_TXT);
    /* Q418 closed: the rules, not a summary of four of them. "Rules fired" carries the denominator, so an empty list
     * below cannot read as "this device detects nothing": it reads as none of the seven having fired yet. */
    {
        unsigned fired = 0;
        for (int r = 0; r < HB_RULE_COUNT; r++)
            if (hb_findings_count_rule((hb_rule_t)r)) fired++;
        snprintf(b, sizeof(b), "%u of %u", fired, (unsigned)HB_RULE_COUNT);
        drow(s_list, "Rules fired", b, fired ? HB_C_WARN : HB_C_TXT2);
        snprintf(b, sizeof(b), "%lu", (unsigned long)hb_findings_total());
        drow(s_list, "Findings", b, hb_findings_total() ? HB_C_WARN : HB_C_TXT2);
        for (int r = 0; r < HB_RULE_COUNT; r++) {
            const uint32_t n = hb_findings_count_rule((hb_rule_t)r);
            if (!n) continue;
            /* The count is the fact; the name beside it is the newest one that rule saw, cut to what a 170 px row
             * holds. A count with no name answers "how many" and not "what", and the store keeps both. */
            hb_finding_t latest;
            if (hb_findings_latest((hb_rule_t)r, &latest) && latest.ssid[0])
                snprintf(b, sizeof(b), "%lu  %.12s", (unsigned long)n, latest.ssid);
            else
                snprintf(b, sizeof(b), "%lu", (unsigned long)n);
            drow(s_list, hb_rule_name((hb_rule_t)r), b, HB_C_WARN);
        }
        hb_finding_t newest[1];
        if (hb_findings_list(newest, 1) == 1) {
            char line[96];
            snprintf(line, sizeof line, "Newest: %s on '%s' - %lu frame(s) in %lu ms.",
                     hb_rule_name(newest[0].rule), newest[0].ssid[0] ? newest[0].ssid : "a hidden network",
                     (unsigned long)newest[0].count, (unsigned long)newest[0].window_ms);
            dnote(s_list, line, HB_C_TXT2);
        }
        if (hb_findings_dropped()) {
            char note[128];
            uint32_t first = 0, last = 0;
            if (hb_findings_dropped_range(&first, &last))
                snprintf(note, sizeof note,
                         "Detail for %lu finding(s), %lu s to %lu s of uptime, was dropped; the counts are exact.",
                         (unsigned long)hb_findings_dropped(),
                         (unsigned long)(first / 1000u), (unsigned long)(last / 1000u));
            else
                snprintf(note, sizeof note,
                         "Detail for %lu finding(s) was dropped to keep the store small; the counts above are exact.",
                         (unsigned long)hb_findings_dropped());
            dnote(s_list, note, HB_C_TXT2);
        }
    }
    // What this network makes visible. PMF required means a forged deauth is
    // dropped before this radio can count it: the detector is blind here, by
    // technology and not by bug.
    const char *pmf = "--";
    uint32_t pmf_col = HB_C_DISABLED;
    if (s_frames) {
        if (s_pmf_required) { pmf = "required: deauth blind"; pmf_col = HB_C_WARN; }
        else if (s_sae) { pmf = "WPA3 (SAE), not parsed"; pmf_col = HB_C_WARN; }
        else if (s_pmf_capable) { pmf = "capable"; pmf_col = HB_C_TXT2; }
        else { pmf = "none seen"; pmf_col = HB_C_TXT2; }
    }
    drow(s_list, "PMF", pmf, pmf_col);

    /* Q267 closed: the two refusal counters the radio layer keeps had no reader on any page. They are the record of
     * the arbiter refusing a second feature the radio it is already serving, and of the radio refusing an
     * operation outright - both facts this page is about. */
    snprintf(b, sizeof(b), "%lu refused", (unsigned long)hb_hal_capture_refusals());
    drow(s_list, "Capture", b, hb_hal_capture_refusals() ? HB_C_WARN : HB_C_TXT2);
    snprintf(b, sizeof(b), "%lu refused", (unsigned long)hb_hal_radio_refusals());
    drow(s_list, "Radio", b, hb_hal_radio_refusals() ? HB_C_WARN : HB_C_TXT2);

    if (s_monitoring && s_frames == 0)
        drow(s_list, "Claim", "not verified: no frames", HB_C_DISABLED);
    else
        drow(s_list, "Claim", hb_detect_claim_label(hb_detect_claim_from_rules(s_deauth > 0 ? 1 : 0, s_deauth > 0)),
                   s_deauth ? HB_C_WARN : HB_C_DISABLED);
    /* Q397: every rule carries a false-positive caveat and nothing drew it - the detector could be shown with
     * the caveat built and never with it read, on a device that sells honest records. Drawn only for a rule whose
     * count is non-zero, so a quiet network carries no column of caveats, and below the Claim row because the
     * verdict is the one row that must not move: the body is a scrolling list, so the caveat costs scroll. */
    if (s_deauth > 0) {
        char fp[200];
        snprintf(fp, sizeof fp, "Deauth: also %s.", hb_rule_false_positives(HB_RULE_DEAUTH));
        dnote(s_list, fp, HB_C_TXT2);
    }
    if (s_twin > 0) {
        char fp[200];
        snprintf(fp, sizeof fp, "Second BSSID: also %s.", hb_rule_false_positives(HB_RULE_TWIN_BSSID));
        dnote(s_list, fp, HB_C_TXT2);
    }

    // Per-BSS frame counts. Not an association list: it is what was heard.
    for (int i = 0; i < s_nbss && i < 3; i++) {
        snprintf(b, sizeof(b), "%02x:%02x %u frames", s_bss[i].bssid[4], s_bss[i].bssid[5],
                 (unsigned)s_bss[i].n);
        drow(s_list, "BSS seen", b, HB_C_TXT2);
    }
    /* Q303 closed: three rows of up to eight, and the page said nothing about the five it left out.
     * Q305 review: two lists on one page, so each count is drawn where its own rows end and names them; the row
     * no longer moves to the top, where it described the list underneath it. */
    hb_app_list_more(s_list, "More BSS", s_nbss < 3 ? s_nbss : 3, s_nbss);
    for (int i = 0; i < s_nssid && i < 3; i++)
        drow(s_list, s_ssid[i], "beacon", HB_C_TXT2);
    hb_app_list_more(s_list, "More SSIDs", s_nssid < 3 ? s_nssid : 3, s_nssid);
}

static void poll_cb(lv_timer_t *t) { (void)t; hop_channel(); refresh(); }

static void page_fill(void);

/* The sheet's page, and the body its rows go into. refresh() cleans s_list and fills it, so the poll rebuilds the rows
 * and leaves the head alone; a word that changes rebuilds the page so the head follows. */
static lv_obj_t *s_page;
static lv_obj_t *s_parent;

static const char *page_word(void)
{
    if (!s_monitoring) return "STOPPED";
    return s_idle_polls >= 2 ? "QUIET" : "WATCHING";
}

static void page_fill(void)
{
    const int16_t W = (int16_t)lv_display_get_horizontal_resolution(NULL);
    const int16_t H = (int16_t)(lv_display_get_vertical_resolution(NULL) - HB_STRIP_H);
    const lv_font_t *df = hb_font_for_cell(7);
    const int16_t foot_h = (int16_t)hb_sheet_foot_h();
    const int16_t foot_y = (int16_t)(H - foot_h);

    hb_sheet_page_t pg;
    hb_sheet_page_begin(&pg, s_parent, "QAREEN > DEFENSE > WATCH", "WIRELESS DEFENSE", page_word());
    s_page = pg.page;
    s_list = pg.body;
    lv_obj_add_event_cb(s_list, list_deleted_cb, LV_EVENT_DELETE, NULL);
    refresh();
    {
        const char *acts[2] = { hb_sheet_back_word(), hb_sheet_turn_word() };
        const uint32_t cols[2] = { HB_C_TXT2, HB_C_TXT2 };
        hb_sheet_footer_back(pg.page, W, foot_y, acts, cols, 2, df);
    }
}

static lv_obj_t *view(lv_obj_t *parent)
{
    /* The sheet's page covers the app's own chrome: its head is the only header. page_fill builds it through
     * hb_sheet_page_begin, so this returns that page rather than drawing a second one around it. */
    hb_ui_app_chrome_hide(true);
    hb_ui_declare_back_place("footer");
    s_parent = parent;
    if (s_poll) { lv_timer_del(s_poll); s_poll = NULL; }
    page_fill();
    s_poll = lv_timer_create(poll_cb, DEFENSE_HOP_MS, NULL);
    return s_page;
}

static hb_result_t start(void) { return start_monitor(); }
static void stop(void)
{
    stop_monitor();
    if (s_poll) { lv_timer_del(s_poll); s_poll = NULL; }
}

/* Q886: no permission, because this page reads no IP network. It holds a monitor lease and reads the frames the
 * radio hears; nothing it does opens a socket. The bit it used to hold stays in the table, unconsumed, until A5's
 * socket layer declares it. */
static const hb_app_t APP = {
    .id = "defense", .name = "Defense", .summary = "Rogue-AP and deauth watch on what this radio hears",
    .cat = HB_CAT_DEFENCE, .perms = 0, .icon = "defense",
    .start = start, .stop = stop, .view = view,
};

hb_result_t hb_app_defense_register(void) { return hb_app_register(&APP); }
