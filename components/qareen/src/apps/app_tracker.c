/* A6 TRACKER WATCH: the app. It scans for BLE advertisements, classifies the tracker families, and says when one has
 * followed.
 *
 * The page's rules, from docs/DESIGN/tracker-watch.md:
 *  - the coverage line is on every state, because it is true in all of them: advertisements only, a tracker that has
 *    stopped advertising is not seen, and an address that rotated is matched on its signature;
 *  - the alert is about the advertisement, not about intent: the sentence carries the count, the span and the two
 *    signal readings, and says "signal strength, not position" beside them, because this tree has no position;
 *  - the alert fires once per row, on the scan that completes the condition, and the finding is written then;
 *  - a scan that could not run says why in the band, and the page never draws an empty list as if it were a complete
 *    one.
 */
#include "hb_apps.h"
#include "hb_hal.h"
#include "hb_tracker.h"
#include "hb_findings.h"
#include "hb_gate.h"
#include "hb_task.h"
#include "hb_app.h"
#include "hb_screens.h"
#include "hb_theme.h"
#include "hb_ui.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* One scan's length, and how often the page scans again while it is open. The condition needs thirty minutes of
 * sightings, so a page that scanned once would be a page that could never alert. */
#define TRK_SCAN_MS 8000
#define TRK_GAP_MS 20000
#define TRK_MAX_DEVS 24

static hb_task_t s_task;
static hb_lease_t s_lease;
static bool s_held;
static volatile bool s_busy, s_scan_done, s_dirty;
static const char *volatile s_refusal;
static uint32_t s_last_scan_ms;
static uint32_t s_next_scan_at;
static bool s_ran_once;
static size_t s_alerting, s_signatures, s_heard, s_sigs;
static lv_obj_t *s_page, *s_parent;
static lv_timer_t *s_poll;

static void reset_page_state(void)
{
    hb_tracker_reset();
    s_refusal = NULL;
    s_busy = s_scan_done = s_dirty = false;
    s_last_scan_ms = 0;
    s_next_scan_at = 0;
    s_ran_once = false;
    s_alerting = s_signatures = 0;
}

static void task_exited(hb_task_t *t, void *ctx)
{
    (void)ctx;
    if (!t->cancel && !s_scan_done) hb_app_note_crash("tracker");
}

static void work(void *arg)
{
    (void)arg;
    hb_hal_radio_reclaim("tracker", "a scan of this app ended without giving the radio back");
    const hb_result_t acquired = hb_hal_radio_acquire("tracker", HB_RADIO_BLE, HB_EFFECT_RADIO_RX, 0, &s_lease);
    if (acquired != HB_OK) {
        /* A radio held by another app is the survey's DEGRADED case: the page says the scan did not run rather than
         * drawing an empty list as if the air were clear. */
        s_refusal = acquired == HB_ERR_PERM
            ? hb_gate_decision_short((hb_gate_decision_t)hb_hal_radio_refusal_decision())
            : acquired == HB_ERR_BUSY ? "the radio is held by another app, so this scan did not run" : "scan did not start";
        s_busy = false;
        s_dirty = true;
        return;
    }
    s_held = true;
    size_t n = 0;
    const hb_result_t scanned = hb_hal_ble_scan(TRK_SCAN_MS, &n);
    if (s_held) hb_hal_radio_give_back(&s_lease, &s_held, "tracker");
    if (scanned != HB_OK) s_refusal = "the scan failed, so nothing was heard";
    else s_ran_once = true;
    s_last_scan_ms = lv_tick_get();
    s_scan_done = true;
    s_busy = false;
    s_dirty = true;
}

/* The result is read on the UI thread, once the worker has finished, so the rows the page draws are the rows this
 * function wrote and the HAL's table is not being filled while it is read. */
static void take_results(void)
{
    hb_ble_dev_t devs[TRK_MAX_DEVS];
    hb_track_sighting_t s[TRK_MAX_DEVS];
    const size_t n = hb_hal_ble_results(devs, TRK_MAX_DEVS);
    for (size_t i = 0; i < n; i++) {
        s[i].adv = devs[i].adv;
        s[i].rssi = devs[i].rssi;
        memcpy(s[i].addr, devs[i].addr, 6);
    }
    /* How many advertisers were heard and how many of them carried a tracker signature: the quiet sentence needs the
     * first number, because "nothing broadcasting a tracker signature" and "nothing was heard at all" are different
     * facts and the page must not print the same words for both. */
    s_heard = n;
    size_t sigs = 0;
    for (size_t i = 0; i < n; i++)
        if (hb_tracker_classify(&devs[i].adv) != HB_TRACK_FAMILY_NONE) sigs++;
    size_t newly = 0;
    s_alerting = hb_tracker_ingest(s, n, lv_tick_get(), &newly);
    s_sigs = sigs;
    hb_track_row_t rows[HB_TRACK_ROWS];
    s_signatures = hb_tracker_rows(rows, HB_TRACK_ROWS);

    /* The record, written on the scan that crosses the condition and not again: the page alerts once, and the chain
     * gets one finding for the row rather than one per scan. */
    for (size_t i = 0; i < s_signatures && newly; i++) {
        if (!rows[i].alerting) continue;
        hb_finding_t f;
        memset(&f, 0, sizeof f);
        f.rule = HB_RULE_TRACKER;
        f.sev = HB_SEV_ALERT;
        f.conf = rows[i].conf;
        f.count = rows[i].detections;
        f.window_ms = rows[i].last_ms - rows[i].first_ms;
        f.radio = 1;                     /* the one radio this board has; the rule table says which */
        memcpy(f.src, rows[i].last_addr, 6);
        (void)hb_findings_add(&f, lv_tick_get());
        newly--;
    }
}

static void scan_start(void)
{
    if (s_busy) return;
    s_refusal = NULL;
    s_busy = true;
    s_scan_done = false;
    hb_task_set_exit(&s_task, task_exited, NULL);
    if (hb_task_start(&s_task, "trk_scan", work, NULL, 6144, 4) != HB_OK) {
        s_refusal = "scan did not start";
        s_busy = false;
    }
    s_dirty = true;
}

typedef enum { TRK_REFUSED = 0, TRK_SCANNING, TRK_QUIET, TRK_SEEN } trk_state_t;

static trk_state_t state_now(void)
{
    if (s_refusal) return TRK_REFUSED;
    if (s_busy) return TRK_SCANNING;
    if (s_signatures) return TRK_SEEN;
    return TRK_QUIET;
}

static const char *state_name(trk_state_t st)
{
    switch (st) {
    case TRK_REFUSED: return "DEGRADED";
    case TRK_SCANNING: return "SCANNING";
    case TRK_SEEN: return s_alerting ? "ALERT" : "WATCHING";
    default: return "QUIET";
    }
}

/* Minutes with one decimal, because "0 minutes" over a forty-second span reads as a measurement of nothing. */
static void span_words(uint32_t ms, char *out, size_t cap)
{
    const unsigned long secs = (unsigned long)(ms / 1000u);
    if (secs < 60) snprintf(out, cap, "%lu s", secs);
    else snprintf(out, cap, "%lu min", secs / 60u);
}

/* The page's one sentence. Every branch says what was measured and what was not. */
static void sentence(trk_state_t st, char *out, size_t cap)
{
    if (st == TRK_REFUSED) {
        snprintf(out, cap, "%s", s_refusal ? s_refusal : "the scan did not run");
        return;
    }
    if (st == TRK_SCANNING) {
        snprintf(out, cap, "%zu signature(s) so far, scanning", s_signatures);
        return;
    }
    if (st == TRK_QUIET) {
        /* Two numbers, because they are two facts: how many advertisers were heard at all, and how many carried a
         * tracker signature. "Nothing is following you" and "nothing was heard" are not the same sentence. */
        snprintf(out, cap, "heard %zu advertiser(s), %zu with a tracker signature - a claim about this scan, not the room",
                 s_heard, s_sigs);
        return;
    }
    hb_track_row_t rows[HB_TRACK_ROWS];
    const size_t n = hb_tracker_rows(rows, HB_TRACK_ROWS);
    for (size_t i = 0; i < n; i++) {
        if (!rows[i].alerting) continue;
        char span[24];
        span_words(rows[i].last_ms - rows[i].first_ms, span, sizeof span);
        snprintf(out, cap, "heard %u %s over %s, signal %d to %d dBm - signal strength, not position",
                 (unsigned)rows[i].detections, rows[i].detections == 1 ? "time" : "times", span,
                 (int)rows[i].rssi_first, (int)rows[i].rssi_last);
        return;
    }
    snprintf(out, cap, "%zu tracker signature(s), none following: %d detections over %d minutes is the condition",
             s_signatures, HB_TRACK_MIN_DETECTIONS, (int)(HB_TRACK_MIN_SPAN_MS / 60000u));
}

static void page_fill(void)
{
    const int16_t W = (int16_t)lv_display_get_horizontal_resolution(NULL);
    const int16_t H = (int16_t)(lv_display_get_vertical_resolution(NULL) - HB_STRIP_H);
    const lv_font_t *df = hb_font_for_cell(7);
    const int16_t foot_h = (int16_t)hb_sheet_foot_h();
    const int16_t foot_y = (int16_t)(H - foot_h);
    char sent[192], sub[96], val[24];
    const trk_state_t st = state_now();
    sentence(st, sent, sizeof sent);

    hb_sheet_page_reserve(hb_sheet_say_h());
    hb_sheet_page_t pg;
    hb_sheet_page_begin(&pg, s_parent, "QAREEN > DEFENCE > TRACKER WATCH", "TRACKER WATCH", state_name(st));
    s_page = pg.page;
    hb_sheet_say_note(sent);
    {
        const int16_t band_h = (int16_t)hb_sheet_say_h();
        lv_obj_t *bl = hb_label(pg.page, sent, s_alerting ? HB_C_WARN : HB_C_TXT2, hb_font_for_cell(5));
        lv_label_set_long_mode(bl, LV_LABEL_LONG_WRAP);
        lv_obj_set_pos(bl, 5, (lv_coord_t)(pg.body_y - band_h));
        lv_obj_set_size(bl, (lv_coord_t)(W - 10), band_h);
        lv_obj_set_style_pad_left(bl, 2, 0);
        lv_obj_set_style_pad_top(bl, 1, 0);
    }

    hb_track_row_t rows[HB_TRACK_ROWS];
    const size_t n = hb_tracker_rows(rows, HB_TRACK_ROWS);
    for (size_t i = 0; i < n; i++) {
        char span[24];
        span_words(rows[i].last_ms - rows[i].first_ms, span, sizeof span);
        snprintf(sub, sizeof sub, "seen %u %s over %s, %d to %d dBm", (unsigned)rows[i].detections,
                 rows[i].detections == 1 ? "time" : "times", span,
                 (int)rows[i].rssi_first, (int)rows[i].rssi_last);
        snprintf(val, sizeof val, "%s", rows[i].alerting ? "ALERT" : "watch");
        hb_sheet_row_static(pg.body, hb_tracker_family_name(rows[i].family), sub, val,
                            rows[i].alerting ? HB_C_WARN : HB_C_TXT2, false);
    }
    if (!n) {
        hb_sheet_row_static(pg.body, "Signatures", "the four families this build recognises",
                            "none yet", HB_C_TXT2, false);
    }
    hb_sheet_row_static(pg.body, "Condition", "3 detections over 30 min, 8 dB apart",
                        "tripwire", HB_C_TXT2, false);
    hb_sheet_row_static(pg.body, "Coverage", "advertisements only; a silent tracker is not seen",
                        "BLE only", HB_C_TXT2, false);

    {
        const char *acts[1] = { hb_sheet_back_word() };
        const uint32_t cols[1] = { HB_C_TXT2 };
        hb_sheet_footer_back(pg.page, W, foot_y, acts, cols, 1, df);
    }
}

static void poll_cb(lv_timer_t *t)
{
    (void)t;
    if (s_scan_done) {
        s_scan_done = false;
        take_results();
        s_next_scan_at = lv_tick_get() + TRK_GAP_MS;
        s_dirty = true;
    }
    if (!s_busy && !s_refusal && s_next_scan_at && lv_tick_elaps(s_next_scan_at - TRK_GAP_MS) >= TRK_GAP_MS &&
        (int32_t)(lv_tick_get() - s_next_scan_at) >= 0) {
        scan_start();
    }
    if (s_dirty) {
        s_dirty = false;
        page_fill();
    }
}

/* The harness's clock does not run for thirty minutes, so a frame of the alerting state is drawn from a seeded
 * history: the same sightings the heuristic would have received, with the times they would have had. It is reachable
 * only under hb_hal_simulated(), so a device cannot take this path, and the frame it draws carries the SIM tag like
 * every other fixture frame. */
static void seed_for_frame(void)
{
    if (!hb_hal_simulated()) return;
    const char *what = getenv("HB_FAKE_TRACKER");
    if (!what || !strcmp(what, "refused")) return;

    hb_ble_dev_t devs[TRK_MAX_DEVS];
    const size_t n = hb_hal_ble_results(devs, TRK_MAX_DEVS);
    const uint32_t now = lv_tick_get();
    const uint32_t at[3] = { now - 31u * 60u * 1000u, now - 15u * 60u * 1000u, now };
    const int8_t rssi[3] = { -80, -74, -68 };
    const size_t rounds = !strcmp(what, "once") ? 1u : 3u;
    for (size_t r = 0; r < rounds; r++) {
        hb_track_sighting_t s[TRK_MAX_DEVS];
        for (size_t i = 0; i < n; i++) {
            s[i].adv = devs[i].adv;
            memcpy(s[i].addr, devs[i].addr, 6);
            /* The address rotates between sightings, as these families' do; the signature is what carries. */
            s[i].addr[5] = (uint8_t)(devs[i].addr[5] + r);
            /* The three readings the fixture's sentence is about, absolute rather than relative: a row that
             * reported "signal -68 to -68" would be a row whose numbers came from arithmetic on the wrong base. */
            s[i].rssi = rssi[r];
        }
        (void)hb_tracker_ingest(s, n, at[r], NULL);
    }
    hb_track_row_t rows[HB_TRACK_ROWS];
    s_signatures = hb_tracker_rows(rows, HB_TRACK_ROWS);
    s_alerting = 0;
    for (size_t i = 0; i < s_signatures; i++) if (rows[i].alerting) s_alerting++;
    s_ran_once = true;
}

static hb_result_t begin(void)
{
    reset_page_state();
    seed_for_frame();
    return HB_OK;
}

static hb_result_t start(void) { return begin(); }

static void stop(void)
{
    /* Cancel only: the worker holds the lease and is the one that gives it back, as in app_ble. A stop that released
     * it here would free the radio under a scan that is still running, and the next app's acquire would succeed
     * against a radio this one is still using. */
    hb_task_cancel(&s_task);
    s_busy = false;
}

static lv_obj_t *view(lv_obj_t *parent)
{
    hb_ui_app_chrome_hide(true);
    hb_ui_declare_back_place("footer");
    s_parent = parent;
    page_fill();
    if (!s_poll) s_poll = lv_timer_create(poll_cb, 200, NULL);
    /* A seeded frame is the state the seed describes: a live scan on top of it would add a sighting the harness never
     * fed and the band would count four where the fixture sent three. Only under the harness, and only when the scene
     * asked for a seed. */
    /* A seeded frame is the state the seed describes, and the refused case is not seeded: it is the scan itself that
     * fails, so that state has to run one. The first version skipped the scan whenever the harness named a case, and
     * the refused frame drew QUIET - a page saying the air was clear when nothing had been heard. */
    {
        const char *seed = getenv("HB_FAKE_TRACKER");
        const bool seeded = hb_hal_simulated() && seed && strcmp(seed, "refused") != 0;
        if (!seeded) scan_start();
    }
    return s_page;
}

static const hb_app_t APP = {
    .id = "tracker", .name = "Tracker Watch", .summary = "Is a tracker following this device",
    .cat = HB_CAT_DEFENCE, .perms = 0, .icon = "bluetooth",
    .start = start, .stop = stop, .view = view,
};

hb_result_t hb_app_tracker_register(void) { return hb_app_register(&APP); }
