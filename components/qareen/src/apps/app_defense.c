#include "hb_apps.h"
#include "hb_claim.h"
#include "hb_hal.h"
#include "hb_log.h"
#include "hb_region.h"
#include "hb_rsn.h"
#include "hb_detect.h"
#include "hb_baseline.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef HB_HOST_BUILD
#include "esp_timer.h"
#endif

// The receive-only caveat, in the list rather than beside it: it is nine lines on a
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
static volatile uint32_t s_deauth, s_beacon, s_probe, s_frames;
static volatile uint8_t s_channel;
static volatile uint32_t s_hop_errors;
static volatile uint8_t s_pmf_capable, s_pmf_required, s_sae;
static uint32_t s_seen_at_poll;
static uint8_t s_idle_polls;
static char s_ssid[MAX_SSID][33];
static uint8_t s_bssid[MAX_SSID][6];
static uint8_t s_sec[MAX_SSID];   /* hb_sec_class_t, for baseline capture */
static char s_baseline_status[64];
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
        // Data frame, not ToDS: address 3 is the BSS. With ToDS set it is
        // the destination, and counting it as a BSS invents networks.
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
    else if (sub == 4) { s_probe++; }                       // probe request
    else return;

    /* The rules are the engine's, not this file's. It parses the same frame the
     * app just counted and answers with findings, so the verdict on screen comes
     * from the code the host suite tests (Q14). Counting frames is not a rule and
     * stays here; deciding that two BSSIDs carrying one SSID is a twin is.
     * Probe requests reach the engine too: they used to return above this
     * point, so the probe-flood rule existed and no frame could ever feed it
     * (QAR-H07). Findings are retained by the engine; this callback keeps no
     * private copy to discard. The channel is the one the sweep is dwelling
     * on, not the zero every finding used to carry. */
    {
        hb_finding_t found[4];
        (void)hb_detect_feed_raw(f, (size_t)len, rssi, channel, now_ms(),
                                 found, sizeof found / sizeof found[0]);
    }
    if (sub != 8) return;

    const uint8_t *bssid = f + 16;
    bool seen_ssid = false, seen_rsn = false;
    uint8_t sec_class = (len >= 36 && (f[34] & 0x10)) ? HB_CLASS_WEP : HB_CLASS_OPEN;
    int ssid_idx = -1;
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
                ssid_idx = found;
                // The twin verdict is the engine's (above); this list only names
                // the networks the radio has heard.
            } else if (s_nssid < MAX_SSID) {
                ssid_idx = s_nssid;
                strncpy(s_ssid[s_nssid], name, 32);
                s_ssid[s_nssid][32] = 0;
                memcpy(s_bssid[s_nssid], bssid, 6);
                s_sec[s_nssid] = HB_CLASS_OPEN;
                s_nssid++;
            }
        } else if (id == 48 && !seen_rsn) {
            seen_rsn = true;
            // The RSN element follows the SSID, so the walk continues instead of
            // returning at the name. On a PMF-required network a forged deauth is
            // dropped before this radio can count it, and the screen says so.
            hb_rsn_info_t r;
            if (hb_rsn_parse(&f[i + 2], l, &r)) {
                if (r.pmf_capable) s_pmf_capable = 1;
                if (r.pmf_required) s_pmf_required = 1;
                if (r.sae) s_sae = 1;
                sec_class = (uint8_t)hb_sec_class_of_rsn(&r, (f[34] & 0x10) != 0);
            } else {
                sec_class = HB_CLASS_UNKNOWN;  /* same answer the engine gives */
            }
        }
        i += 2 + l;
    }
    /* Class and BSSID in a baseline entry must come from the same AP. */
    if (ssid_idx >= 0 && memcmp(s_bssid[ssid_idx], bssid, 6) == 0)
        s_sec[ssid_idx] = sec_class;
}

/* Q364: this returned void, so the radio refusal died here and the manager set RUNNING over it: the app list
 * said defense was running, the page was drawn, and no frame was ever seen. It returns the result now. */
/* A failed release keeps the only lease copy: clearing s_held anyway lost
 * it, and the next acquire overwrote the lease with HB_LEASE_NONE. */
static void release_lease(void)
{
    if (s_held && hb_hal_radio_release(&s_lease) == HB_OK) s_held = false;
}

static hb_result_t start_monitor(void)
{
    if (s_monitoring) return HB_OK;
    release_lease();   /* retry a release an earlier stop could not land */
    if (s_held) return hb_app_refuse("the radio lease, which would not release");
    if (hb_hal_radio_acquire("defense", HB_RADIO_MONITOR, &s_lease) != HB_OK) {
        HB_LOGW("defense", "radio busy: %s", hb_hal_radio_owner());
        char what[64];
        snprintf(what, sizeof(what), "the radio, held by %s", hb_hal_radio_owner());
        return hb_app_refuse(what);
    }
    s_deauth = s_beacon = s_probe = s_frames = 0;
    s_channel = 0;
    s_hop_errors = 0;
    s_baseline_status[0] = 0;
    s_pmf_capable = s_pmf_required = s_sae = 0;
    s_nssid = 0;
    s_nbss = 0;
    s_seen_at_poll = 0;
    s_idle_polls = 0;
    s_held = true;
    if (hb_hal_wifi_promiscuous("defense", true, frame_cb) != HB_OK) {
        release_lease();
        return hb_app_refuse("the monitor interface, which would not go into promiscuous mode");
    }
    /* The sweep the note describes starts here: dwell on the band's first
     * channel, then hop every 400 ms from the poll timer. A monitor that cannot
     * move the receiver is not sweeping, and saying so is better than a page
     * that describes a sweep while hearing one channel. */
    const hb_region_policy_t *pol = hb_region_policy(hb_region_current());
    if (hb_hal_wifi_set_channel("defense", pol->chan_min) != HB_OK) {
        hb_hal_wifi_promiscuous("defense", false, NULL);
        release_lease();
        return hb_app_refuse("the receiver channel, which would not move");
    }
    s_channel = pol->chan_min;
    s_monitoring = true;
    HB_LOGI("defense", "passive monitor started, sweeping %u channels (%s)",
            (unsigned)hb_region_channel_count(pol->region), pol->name);
    return HB_OK;
}

static void hop_channel(void)
{
    if (!s_monitoring) return;
    /* The band is the region's, not a literal: on unknown-restrictive, the
     * fail-closed default, and on US, the top two channels of the 2.4 GHz band
     * are outside it, and a hop that counts a fixed width instead of the band's
     * top spends two dwells of every sweep where the domain does not allow the
     * receiver to sit. */
    const uint8_t next = hb_region_next_channel(hb_region_current(), s_channel);
    if (hb_hal_wifi_set_channel("defense", next) == HB_OK) s_channel = next;
    else {
        s_hop_errors++;   /* counted and drawn; a sweep that stopped moving must not look like one */
        s_channel = next; /* and move on: retrying one dead channel stalls the sweep */
    }
}

/* Baseline capture is an explicit press, never automatic: marking a network
 * known silences a detection, so it goes through the gated writer and the
 * record names the network. The first heard SSID is the candidate; the
 * status line says which one was captured or why the gate refused. */
static void baseline_cb(lv_event_t *e)
{
    (void)e;
    if (!s_monitoring) {
        snprintf(s_baseline_status, sizeof s_baseline_status, "not monitoring");
    } else if (s_nssid == 0) {
        snprintf(s_baseline_status, sizeof s_baseline_status, "no network heard yet");
    } else {
        const hb_result_t r = hb_baseline_set(s_ssid[0], s_sec[0], s_bssid[0], false,
                                              "defense:baseline");
        if (r == HB_OK)
            snprintf(s_baseline_status, sizeof s_baseline_status, "known: %.24s", s_ssid[0]);
        else
            snprintf(s_baseline_status, sizeof s_baseline_status, "refused: %s", hb_result_name(r));
    }
    /* refresh is defined below; the poll timer redraws within 600 ms. */
}

static void stop_monitor(void)
{
    if (!s_monitoring) return;
    hb_hal_wifi_promiscuous("defense", false, NULL);
    release_lease();
    s_monitoring = false;
    s_channel = 0;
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
    hb_app_note(s_list, DEFENSE_NOTE, HB_C_TXT2);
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
    if (hb_hal_radio_killed())
        snprintf(b, sizeof(b), "KILLED: %s", hb_hal_radio_kill_reason());
    else if (!s_monitoring) snprintf(b, sizeof(b), "stopped");
    else if (s_idle_polls >= 2) snprintf(b, sizeof(b), "MONITORING, NO FRAMES");
    else snprintf(b, sizeof(b), "MONITORING");
    hb_app_row(s_list, "State", b, hb_hal_radio_killed() ? HB_C_DANGER
               : !s_monitoring ? HB_C_DISABLED : (s_idle_polls >= 2 ? HB_C_WARN : HB_C_OK));
    if (s_monitoring) {
        snprintf(b, sizeof(b), "%u of %u%s", (unsigned)hb_hal_wifi_channel(),
                 (unsigned)hb_region_channel_count(hb_region_current()),
                 s_hop_errors ? " (hop errors)" : "");
        hb_app_row(s_list, "Channel", b, s_hop_errors ? HB_C_WARN : HB_C_TXT);
    }
    // Frames and our own drops on one row: the count is only worth reading next
    // to what this callback threw away to keep it.
    uint32_t cap_frames = 0, cap_drops = 0;
    hb_hal_wifi_capture_stats(&cap_frames, &cap_drops);
    snprintf(b, sizeof(b), "%lu  (%lu dropped)", (unsigned long)s_frames, (unsigned long)cap_drops);
    hb_app_row(s_list, "Frames seen", b, cap_drops ? HB_C_WARN : HB_C_TXT);
    snprintf(b, sizeof(b), "%lu", (unsigned long)s_beacon);
    hb_app_row(s_list, "Beacons", b, HB_C_TXT);
    snprintf(b, sizeof(b), "%lu", (unsigned long)s_deauth);
    hb_app_row(s_list, "Deauth / disassoc", b, s_deauth ? HB_C_DANGER : HB_C_TXT);
    snprintf(b, sizeof(b), "%lu", (unsigned long)s_probe);
    hb_app_row(s_list, "Probe requests", b, HB_C_TXT);
    /* Findings are retained by the engine, not counted privately here and
     * thrown away: every rule's count and the newest finding are drawn from
     * the same record the host suite tests. */
    {
        const uint32_t twin = hb_detect_rule_count(HB_RULE_TWIN_BSSID)
                            + hb_detect_rule_count(HB_RULE_TWIN_SEC)
                            + hb_detect_rule_count(HB_RULE_TWIN_BASELINE)
                            + hb_detect_rule_count(HB_RULE_OPEN_DOWNGRADE);
        snprintf(b, sizeof(b), "%lu", (unsigned long)twin);
        hb_app_row(s_list, "2nd BSSID", b, twin ? HB_C_WARN : HB_C_TXT);
        hb_finding_t kept[HB_FINDINGS_RETAINED];
        const size_t nk = hb_detect_findings(kept, HB_FINDINGS_RETAINED);
        snprintf(b, sizeof(b), "%lu kept, %lu total",
                 (unsigned long)nk, (unsigned long)hb_detect_finding_total());
        hb_app_row(s_list, "Findings", b,
                   hb_detect_finding_total() ? HB_C_WARN : HB_C_TXT2);
        if (nk > 0) {
            const hb_finding_t *last = &kept[nk - 1];
            snprintf(b, sizeof(b), "%s ch %u", hb_rule_name(last->rule),
                     (unsigned)last->chan);
            hb_app_row(s_list, "Latest", b, HB_C_WARN);
        }
        if (hb_detect_finding_overwritten()) {
            snprintf(b, sizeof(b), "%lu overwritten",
                     (unsigned long)hb_detect_finding_overwritten());
            hb_app_row(s_list, "Findings ring", b, HB_C_WARN);
        }
    }
    snprintf(b, sizeof(b), "%u known%s%s", (unsigned)hb_detect_baseline_count(),
             s_baseline_status[0] ? " - " : "", s_baseline_status);
    hb_app_row(s_list, "Baseline", b, HB_C_TXT2);
    // What this network makes visible. PMF required means a forged deauth is
    // dropped before this radio can count it: the detector is blind here, by
    // technology and not by bug.
    const char *pmf = "--";
    uint32_t pmf_col = HB_C_DISABLED;
    if (s_frames) {
        if (s_pmf_required) { pmf = "required seen: forged deauths dropped"; pmf_col = HB_C_WARN; }
        else if (s_sae) { pmf = "SAE seen"; pmf_col = HB_C_TXT2; }
        else if (s_pmf_capable) { pmf = "capable seen"; pmf_col = HB_C_TXT2; }
        else { pmf = "none seen"; pmf_col = HB_C_TXT2; }
    }
    hb_app_row(s_list, "PMF", pmf, pmf_col);

    /* Q267: the two refusal counters the radio layer keeps had no reader on any page. They are the record of
     * the arbiter refusing a second feature the radio it is already serving, and of the radio refusing an
     * operation outright - both facts this page is about. */
    snprintf(b, sizeof(b), "%lu refused", (unsigned long)hb_hal_capture_refusals());
    hb_app_row(s_list, "Capture", b, hb_hal_capture_refusals() ? HB_C_WARN : HB_C_TXT2);
    snprintf(b, sizeof(b), "%lu refused", (unsigned long)hb_hal_radio_refusals());
    hb_app_row(s_list, "Radio", b, hb_hal_radio_refusals() ? HB_C_WARN : HB_C_TXT2);

    {
        int rules_fired = 0;
        for (int r = 0; r < HB_RULE_COUNT; r++)
            if (hb_detect_rule_count((hb_rule_t)r) > 0) rules_fired++;
        if (s_monitoring && s_frames == 0)
            hb_app_row(s_list, "Claim", "not verified: no frames", HB_C_DISABLED);
        else
            hb_app_row(s_list, "Claim",
                       hb_detect_claim_label(hb_detect_claim_from_rules(rules_fired, false)),
                       rules_fired ? HB_C_WARN : HB_C_DISABLED);
    }
    /* Q397: every rule carries a false-positive caveat and nothing drew it - the detector could be shown with
     * the caveat built and never with it read, on a device that sells honest records. Drawn only for a rule whose
     * count is non-zero, so a quiet network carries no column of caveats, and below the Claim row because the
     * verdict is the one row that must not move: the body is a scrolling list, so the caveat costs scroll. */
    if (s_deauth > 0) {
        char fp[200];
        snprintf(fp, sizeof fp, "Deauth: also %s.", hb_rule_false_positives(HB_RULE_DEAUTH));
        hb_app_note(s_list, fp, HB_C_TXT2);
    }
    if (hb_detect_rule_count(HB_RULE_TWIN_BSSID) > 0) {
        char fp[200];
        snprintf(fp, sizeof fp, "Second BSSID: also %s.", hb_rule_false_positives(HB_RULE_TWIN_BSSID));
        hb_app_note(s_list, fp, HB_C_TXT2);
    }
    if (hb_detect_rule_count(HB_RULE_PROBE) > 0) {
        char fp[200];
        snprintf(fp, sizeof fp, "Probe flood: also %s.", hb_rule_false_positives(HB_RULE_PROBE));
        hb_app_note(s_list, fp, HB_C_TXT2);
    }
    if (hb_detect_rule_count(HB_RULE_BEACON) > 0) {
        char fp[200];
        snprintf(fp, sizeof fp, "Beacon flood: also %s.", hb_rule_false_positives(HB_RULE_BEACON));
        hb_app_note(s_list, fp, HB_C_TXT2);
    }

    // Per-BSS frame counts. Not an association list: it is what was heard.
    for (int i = 0; i < s_nbss && i < 3; i++) {
        snprintf(b, sizeof(b), "%02x:%02x %u frames", s_bss[i].bssid[4], s_bss[i].bssid[5],
                 (unsigned)s_bss[i].n);
        hb_app_row(s_list, "BSS seen", b, HB_C_TXT2);
    }
    /* Q303: three rows of up to eight, and the page said nothing about the five it left out.
     * Q305 review: two lists on one page, so each count is drawn where its own rows end and names them; the row
     * no longer moves to the top, where it described the list underneath it. */
    hb_app_list_more(s_list, "More BSS", s_nbss < 3 ? s_nbss : 3, s_nbss);
    for (int i = 0; i < s_nssid && i < 3; i++)
        hb_app_row(s_list, s_ssid[i], "beacon", HB_C_TXT2);
    hb_app_list_more(s_list, "More SSIDs", s_nssid < 3 ? s_nssid : 3, s_nssid);
}

static uint32_t s_poll_ticks;
static void poll_cb(lv_timer_t *t)
{
    (void)t;
    s_poll_ticks++;
    if (s_poll_ticks % 2 == 0) hop_channel();   /* 400 ms dwell */
    if (s_poll_ticks % 3 == 0) refresh();       /* 600 ms redraw */
}

static void toggle_cb(lv_event_t *e)
{
    (void)e;
    if (s_monitoring) stop_monitor();
    else start_monitor();
    refresh();
}

static lv_obj_t *view(lv_obj_t *parent)
{
    // Heights from the region (D93). The note lives in the body, not beside it:
    // it runs to nine lines on a 170 px board, which left no room for the rows or
    // the bar. Inside the scroll it stays readable and the button stays on screen.
    lv_obj_t *bar = hb_app_bar(parent);
    hb_button(bar, "START / STOP", HB_C_OK, toggle_cb, NULL);
    hb_button(bar, "BASELINE", HB_C_BLUE, baseline_cb, NULL);
    lv_obj_update_layout(bar);
    const int body_h = hb_app_body_for((int)lv_obj_get_height(bar));
    lv_obj_t *p = hb_app_panel(parent, "WIRELESS DEFENSE", body_h);
    lv_obj_t *body = hb_app_body_h(p, body_h);
    lv_obj_set_style_pad_row(body, 2, 0);
    s_list = body;
    lv_obj_move_to_index(p, 0);
    s_poll_ticks = 0;
    s_poll = lv_timer_create(poll_cb, 200, NULL);
    refresh();
    hb_app_body_fit(body);
    return body;
}

static hb_result_t start(void) { return start_monitor(); }
static void stop(void)
{
    stop_monitor();
    if (s_poll) { lv_timer_del(s_poll); s_poll = NULL; }
}

static const hb_app_t APP = {
    .id = "defense", .name = "Defense Center", .summary = "Rogue AP and deauth anomaly watch",
    .cat = HB_CAT_DEFENSIVE, .perms = HB_PERM_NET_READ, .icon = "defense",
    .start = start, .stop = stop, .view = view,
};

void hb_app_defense_register(void) { hb_app_register(&APP); }
