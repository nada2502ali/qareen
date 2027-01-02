/* A9 BLE SPAM WATCH: the app. It listens to advertisements for a window and says whether the air is carrying a flood of
 * pairing offers, and if so, of which kind and from how many addresses.
 *
 * The page's rules, from docs/DESIGN/ble-spam-watch.md:
 *  - the discriminator is a rate, not a packet. A pair of earbuds advertises Fast Pair and is not an attack; sixty
 *    addresses doing it inside twenty seconds is. So the count comes first and the rows are its detail;
 *  - the rate is divided by the time the radio was actually listening, not by the window it was asked for. A radio
 *    shared with another app listens for part of the window and hears part of the flood, and dividing by the window
 *    would turn a flood into a quiet room. The duty is printed with the counts, and a reduced duty is its own state;
 *  - the baseline is the room's own rate, learned from the windows that were not floods, so an office with eight phones
 *    in it does not read as an attack;
 *  - the coverage line is on every state: legacy advertisements only, so an advertiser using extended advertising is
 *    not seen by this build at all;
 *  - it transmits nothing and joins nothing: the only effect is HB_EFFECT_RADIO_RX.
 */
#include "hb_apps.h"
#include "hb_ble_adv.h"
#include "hb_hal.h"
#include "hb_log.h"
#include "hb_screens.h"
#include "hb_spam.h"
#include "hb_task.h"
#include "hb_ui.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SPAM_WINDOW_MS 20000u
/* An advertisement a second from one address is a device. Eight a second from six or more addresses of one class is a
 * flood: the published spam tools send pairing offers from a rotating address list far faster than that, and a room's
 * ordinary traffic stays well under it. Both numbers are the page's, and the page says what they are. */
#define SPAM_FLOOD_RATE10 80u
#define SPAM_MIN_ADDRS 6u
#define SPAM_DUTY_MIN 70u

static lv_obj_t *s_page, *s_parent;
static lv_timer_t *s_poll;
static hb_task_t s_task;
static hb_lease_t s_lease;
static bool s_held, s_busy, s_ran;
static const char *s_refusal;
static hb_spam_window_t s_window;
static uint32_t s_scanned_ms, s_window_ms;
static uint32_t s_baseline10;   /* the busiest class rate this room has shown while not flooding, per second x10 */

static void watch_cb(const uint8_t *data, uint8_t len, int8_t rssi, const uint8_t addr[6])
{
    (void)rssi;
    hb_ble_adv_t adv;
    hb_ble_adv_parse(data, len, &adv);
    (void)hb_spam_feed(&s_window, &adv, addr, lv_tick_get());
}

static void work(void *arg)
{
    (void)arg;
    hb_hal_radio_reclaim("spam", "a watch of this app ended without giving the radio back");
    const hb_result_t acquired = hb_hal_radio_acquire("spam", HB_RADIO_BLE, HB_EFFECT_RADIO_RX, 0, &s_lease);
    if (acquired != HB_OK) {
        s_refusal = acquired == HB_ERR_BUSY ? "the radio is held by another app, so nothing was listened to"
                                            : "the radio would not start a scan";
        s_busy = false;
        return;
    }
    s_held = true;
    hb_spam_open(&s_window, lv_tick_get());
    uint32_t scanned = 0;
    const hb_result_t r = hb_hal_ble_watch(watch_cb, SPAM_WINDOW_MS, &scanned);
    if (s_held) hb_hal_radio_give_back(&s_lease, &s_held, "spam");
    if (r != HB_OK) {
        /* A refusal is a state the page draws, and a log line so a sweep or a console shows why the window has no
         * counts in it: a page that said "nothing heard" about a scan that never ran is the defect this line avoids. */
        HB_LOGE("spam", "watch failed: %s", hb_result_name(r));
        s_refusal = "the scan failed, so nothing was heard";
        s_busy = false;
        return;
    }
    s_scanned_ms = scanned;
    s_window_ms = SPAM_WINDOW_MS;
    s_ran = true;
    s_busy = false;
}

static uint32_t rate10(const hb_spam_class_window_t *c)
{
    if (!s_scanned_ms) return 0;
    return (uint32_t)c->advertisements * 10000u / s_scanned_ms;
}

static uint32_t duty_pct(void)
{
    if (!s_window_ms) return 0;
    return s_scanned_ms * 100u / s_window_ms;
}

static uint32_t flood_threshold10(void)
{
    const uint32_t learned = s_baseline10 * 4u;
    return learned > SPAM_FLOOD_RATE10 ? learned : SPAM_FLOOD_RATE10;
}

static hb_spam_class_t busiest(void)
{
    hb_spam_class_t best = HB_SPAM_NONE;
    uint32_t top = 0;
    for (int c = 1; c <= HB_SPAM_CLASSES; c++) {
        const uint32_t r = rate10(&s_window.per[c - 1]);
        if (r > top) { top = r; best = (hb_spam_class_t)c; }
    }
    return best;
}

typedef enum { SP_REFUSED = 0, SP_SCANNING, SP_FLOOD, SP_DEGRADED, SP_QUIET } sp_state_t;

static sp_state_t state_now(void)
{
    if (s_refusal) return SP_REFUSED;
    if (s_busy || !s_ran) return SP_SCANNING;
    /* The duty is checked before the flood, and that order is the page's point: a radio that listened for 8 of 20 s
     * heard a fifth of what the air carried, so a flood measured through it is a floor and not a count. The sentence
     * carries both the rate and the caveat; a page that named the flood and dropped the caveat would be claiming a
     * measurement the radio did not make. */
    if (duty_pct() < SPAM_DUTY_MIN) return SP_DEGRADED;
    for (int c = 1; c <= HB_SPAM_CLASSES; c++) {
        const hb_spam_class_window_t *w = &s_window.per[c - 1];
        if (rate10(w) >= flood_threshold10() && w->addresses >= SPAM_MIN_ADDRS) return SP_FLOOD;
    }
    return SP_QUIET;
}

static const char *state_name(sp_state_t s)
{
    switch (s) {
    case SP_REFUSED:  return "REFUSED";
    case SP_SCANNING: return "LISTENING";
    case SP_FLOOD:    return "FLOOD";
    case SP_DEGRADED: return "DEGRADED";
    default:          return "QUIET";
    }
}

/* The page's one sentence: what it heard, and what that does not mean. */
static void sentence(sp_state_t st, char *out, size_t cap)
{
    const unsigned long secs = (unsigned long)((s_scanned_ms + 500u) / 1000u);
    if (st == SP_REFUSED) { snprintf(out, cap, "%s", s_refusal ? s_refusal : "the radio"); return; }
    if (st == SP_SCANNING) { snprintf(out, cap, "listening now, %lu s a window", (unsigned long)(SPAM_WINDOW_MS / 1000u)); return; }
    if (st == SP_FLOOD) {
        const hb_spam_class_t c = busiest();
        const hb_spam_class_window_t w = hb_spam_counts(&s_window, c);
        snprintf(out, cap, "%u pairing offer(s) of one kind from %s%u address(es) in %lu s, %lu a second - a room does not do that",
                 (unsigned)w.advertisements, w.capped ? "at least " : "", (unsigned)w.addresses, secs,
                 (unsigned long)(rate10(&w) / 10u));
        return;
    }
    if (st == SP_DEGRADED) {
        const hb_spam_class_t c = busiest();
        const hb_spam_class_window_t w = c ? hb_spam_counts(&s_window, c) : (hb_spam_class_window_t){ 0 };
        snprintf(out, cap, "listened for %lu of %lu s, so these counts are a floor - %u pairing offer(s) from %s%u address(es) is %lu a second",
                 secs, (unsigned long)(s_window_ms / 1000u), (unsigned)w.advertisements, w.capped ? "at least " : "",
                 (unsigned)w.addresses, (unsigned long)(rate10(&w) / 10u));
        return;
    }
    {
        const hb_spam_class_t c = busiest();
        const hb_spam_class_window_t w = c ? hb_spam_counts(&s_window, c) : (hb_spam_class_window_t){ 0 };
        if (!c || !w.advertisements)
            snprintf(out, cap, "no pairing offer of the three kinds in %lu s of listening - that is not the same as an empty room", secs);
        else
            snprintf(out, cap, "%lu a second at most, of %s - this room's ordinary rate, not a flood",
                     (unsigned long)(rate10(&w) / 10u), hb_spam_class_name(c));
    }
}

static void page_fill(void)
{
    const int16_t W = (int16_t)lv_display_get_horizontal_resolution(NULL);
    const int16_t H = (int16_t)(lv_display_get_vertical_resolution(NULL) - HB_STRIP_H);
    const lv_font_t *df = hb_font_for_cell(7);
    const int16_t foot_h = (int16_t)hb_sheet_foot_h();
    const int16_t foot_y = (int16_t)(H - foot_h);
    char sent[192], sub[96], val[24];
    const sp_state_t st = state_now();
    sentence(st, sent, sizeof sent);

    hb_sheet_page_reserve(hb_sheet_say_h());
    hb_sheet_page_t pg;
    hb_sheet_page_begin(&pg, s_parent, "QAREEN > DEFENCE > BLE SPAM WATCH", "BLE SPAM WATCH", state_name(st));
    s_page = pg.page;
    hb_sheet_say_note(sent);
    {
        const int16_t band_h = (int16_t)hb_sheet_say_h();
        lv_obj_t *bl = hb_label(pg.page, sent, st == SP_FLOOD ? HB_C_WARN : HB_C_TXT2, hb_font_for_cell(5));
        lv_label_set_long_mode(bl, LV_LABEL_LONG_WRAP);
        lv_obj_set_pos(bl, 5, (lv_coord_t)(pg.body_y - band_h));
        lv_obj_set_size(bl, (lv_coord_t)(W - 10), band_h);
        lv_obj_set_style_pad_left(bl, 2, 0);
        lv_obj_set_style_pad_top(bl, 1, 0);
    }

    for (int c = 1; c <= HB_SPAM_CLASSES; c++) {
        const hb_spam_class_t k = (hb_spam_class_t)c;
        const hb_spam_class_window_t w = hb_spam_counts(&s_window, k);
        const char *name = hb_spam_class_name(k);
        if (!w.advertisements) {
            snprintf(sub, sizeof sub, "no advertisement of this kind");
            snprintf(val, sizeof val, "0");
        } else {
            snprintf(sub, sizeof sub, "%u advert(s) from %s%u address(es)", (unsigned)w.advertisements,
                     w.capped ? "at least " : "", (unsigned)w.addresses);
            snprintf(val, sizeof val, "%lu/s", (unsigned long)(rate10(&w) / 10u));
        }
        hb_sheet_row_static(pg.body, name ? name : "unknown class", sub, val,
                            rate10(&w) >= flood_threshold10() && w.addresses >= SPAM_MIN_ADDRS ? HB_C_WARN : HB_C_TXT2, false);
    }
    {
        snprintf(val, sizeof val, "%lu%%", (unsigned long)duty_pct());
        hb_sheet_row_static(pg.body, "Listening", "the time the radio actually scanned",
                            val, duty_pct() < SPAM_DUTY_MIN ? HB_C_WARN : HB_C_TXT2, false);
    }
    {
        snprintf(sub, sizeof sub, "this room while it was not flooding, %u/s trips it", (unsigned)(flood_threshold10() / 10u));
        snprintf(val, sizeof val, "%lu/s", (unsigned long)(s_baseline10 / 10u));
        hb_sheet_row_static(pg.body, "Baseline", sub, val, HB_C_TXT2, false);
    }
    hb_sheet_row_static(pg.body, "Coverage", "legacy advertisements only",
                        "partial", HB_C_TXT2, false);

    {
        const char *acts[1] = { hb_sheet_back_word() };
        const uint32_t cols[1] = { HB_C_TXT2 };
        hb_sheet_footer_back(pg.page, W, foot_y, acts, cols, 1, df);
    }
}

static void poll_cb(lv_timer_t *t)
{
    (void)t;
    if (!s_busy && s_ran) {
        /* The baseline is learned after the window closes and before the page draws it: the busiest class rate of a
         * window that did not flood, kept as the highest such rate seen. A flood never raises the baseline, or a page
         * left running through one attack would learn the attack as normal. */
        for (int c = 1; c <= HB_SPAM_CLASSES; c++) {
            const hb_spam_class_window_t *w = &s_window.per[c - 1];
            const uint32_t r = rate10(w);
            if (r < flood_threshold10() && r > s_baseline10) s_baseline10 = r;
        }
    }
    page_fill();
}

static void watch_start(void)
{
    if (s_busy) return;
    s_refusal = NULL;
    s_busy = true;
    s_ran = false;
    s_scanned_ms = s_window_ms = 0;
    hb_task_set_exit(&s_task, NULL, NULL);
    if (hb_task_start(&s_task, "spam_watch", work, NULL, 6144, 4) != HB_OK) {
        s_refusal = "the watch did not start";
        s_busy = false;
    }
}

/* Nothing here can fail: the window is opened by the worker that runs the watch, so a start that reported a failure it
 * did not have - or a success it could not check - would be a sentence the framework cannot hear. */
static hb_result_t start(void)
{
    s_baseline10 = 0;
    s_ran = false;
    s_refusal = NULL;
    return HB_OK;
}

static void stop(void)
{
    /* Cancel only: the worker holds the lease and gives it back, as in app_ble. */
    hb_task_cancel(&s_task);
    s_busy = false;
}

static lv_obj_t *view(lv_obj_t *parent)
{
    hb_ui_app_chrome_hide(true);
    hb_ui_declare_back_place("footer");
    s_parent = parent;
    page_fill();
    if (!s_poll) s_poll = lv_timer_create(poll_cb, 400, NULL);
    if (!s_ran && !s_busy) watch_start();
    return s_page;
}

static const hb_app_t APP = {
    .id = "spam", .name = "BLE Spam Watch", .summary = "Is the air full of pairing offers",
    .cat = HB_CAT_DEFENCE, .perms = 0, .icon = "bluetooth",
    .start = start, .stop = stop, .view = view,
};

hb_result_t hb_app_spam_register(void) { return hb_app_register(&APP); }
