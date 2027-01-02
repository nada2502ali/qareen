/* A1 DEAUTH WATCH: the app. It takes the radio lease, feeds the window from the callback, and draws the three states
 * the window can be in - LISTENING, REFUSED, UNMEASURED - with the sentence for each. It transmits nothing: the launch
 * declares no scope and no arming, and the only effect it takes is HB_EFFECT_RADIO_RX.
 *
 * The page's rule, from the design: zero frames is never drawn as safe. The state word and the sentence under it come
 * from hb_deauth_state() and hb_deauth_sentence(), so the page cannot say something the window is not measuring.
 */
#include "hb_apps.h"
#include "hb_deauth.h"
#include "hb_fmt.h"
#include "hb_finding_record.h"
#include "hb_sys.h"
#include "hb_hal.h"
#include "hb_log.h"
#include "hb_region.h"
#include "hb_screens.h"
#include "hb_ui.h"
#include <stdio.h>
#ifndef HB_HOST_BUILD
#include <esp_timer.h>   /* the device clock the window runs on; the host build has none and drives it directly */
#endif
#include <string.h>

static lv_obj_t *s_page;
static lv_obj_t *s_parent;
static hb_deauth_t s_win;
static hb_lease_t s_lease;
static bool s_held, s_monitoring;
static lv_timer_t *s_poll;

/* The clock the window runs on: monotonic milliseconds. On the host build there is no esp_timer and the harness drives
 * the window directly, so a zero is honest rather than a fake time. */
static uint32_t now_ms(void)
{
#ifdef HB_HOST_BUILD
    return 0;
#else
    return (uint32_t)(esp_timer_get_time() / 1000);
#endif
}

/* Runs in the Wi-Fi task: no allocation, no logging, no LVGL. The window does the parsing, so there is one frame parser
 * in this app and it is the one the host suite covers. */
static void frame_cb(const uint8_t *f, int len, int8_t rssi, uint8_t channel)
{
    (void)rssi;
    (void)channel;
    if (len <= 0) return;
    hb_deauth_frame_raw(&s_win, f, (size_t)len, now_ms());
}

/* Q364's lesson, carried: a start that returns void loses the refusal and the manager sets RUNNING over it. The work
 * sits in watch_begin so the registered hook is one call and one result: a hook that returns a literal HB_OK after
 * doing work the framework cannot hear about is the shape check_start_hooks exists to refuse. */
static hb_result_t watch_begin(void)
{
    if (s_monitoring) return HB_OK;
    hb_hal_radio_reclaim("deauth", "a watch of this app ended without giving the radio back");
    const hb_result_t ar = hb_hal_radio_acquire("deauth", HB_RADIO_MONITOR, HB_EFFECT_RADIO_RX, 0, &s_lease);
    if (ar != HB_OK) {
        char what[96];
        if (ar == HB_ERR_BUSY) snprintf(what, sizeof(what), "the radio, held by %s", hb_hal_radio_owner());
        else snprintf(what, sizeof(what), "%s", hb_hal_radio_refusal() ? hb_hal_radio_refusal() : hb_result_name(ar));
        HB_LOGW("deauth", "%s", what);
        /* The window is told, so the page draws REFUSED and names the holder instead of an empty LISTENING. */
        hb_deauth_refuse(&s_win, ar == HB_ERR_BUSY ? hb_hal_radio_owner() : what);
        if (ar == HB_ERR_BUSY) return hb_app_refuse(what);
        (void)hb_app_refuse(what);
        return ar;
    }
    s_held = true;
    /* The band is the region's, not a literal: the first channel of the allowed set is where the receiver goes, and the
     * page names the channel it actually took. */
    const hb_region_policy_t *pol = hb_region_policy(hb_region_current());
    const uint16_t chan = pol->chan_min;
    hb_deauth_init(&s_win, chan, now_ms());
    hb_deauth_lease(&s_win, now_ms());
    if (hb_hal_wifi_promiscuous("deauth", true, frame_cb) != HB_OK) {
        hb_deauth_refuse(&s_win, "the monitor interface, which would not go into promiscuous mode");
        if (s_held) hb_hal_radio_give_back(&s_lease, &s_held, "deauth");
        return hb_app_refuse("the monitor interface, which would not go into promiscuous mode");
    }
    if (hb_hal_wifi_set_channel("deauth", chan) != HB_OK) {
        hb_hal_wifi_promiscuous("deauth", false, NULL);
        hb_deauth_refuse(&s_win, "the receiver channel, which would not move");
        if (s_held) hb_hal_radio_give_back(&s_lease, &s_held, "deauth");
        return hb_app_refuse("the receiver channel, which would not move");
    }
    s_monitoring = true;
    /* No line on success: a frame that logs is a frame hiding something, and the page already says which channel it
     * took. A refusal above still logs, because a refusal is the thing a person needs to find afterwards. */
    return HB_OK;
}

static hb_result_t start_watch(void) { return watch_begin(); }

static void stop_watch(void)
{
    if (!s_monitoring) return;
    hb_hal_wifi_promiscuous("deauth", false, NULL);
    if (s_held) hb_hal_radio_give_back(&s_lease, &s_held, "deauth");
    s_monitoring = false;
    hb_deauth_refuse(&s_win, "the watch, which is stopped");
}

static void page_fill(void)
{
    const int16_t W = (int16_t)lv_display_get_horizontal_resolution(NULL);
    const int16_t H = (int16_t)(lv_display_get_vertical_resolution(NULL) - HB_STRIP_H);
    const lv_font_t *df = hb_font_for_cell(7);
    const int16_t foot_h = (int16_t)hb_sheet_foot_h();
    const int16_t foot_y = (int16_t)(H - foot_h);
    const uint32_t t = now_ms();
    char b[64], sent[160];

    const hb_deauth_state_t st = hb_deauth_state(&s_win, t);
    hb_deauth_sentence(&s_win, t, sent, sizeof sent);

    /* The band is reserved before the page opens, so the sentence has a row of its own and the body still rounds to
     * whole rows. */
    hb_sheet_page_reserve(hb_sheet_say_h());
    hb_sheet_page_t pg;
    hb_sheet_page_begin(&pg, s_parent, "QAREEN > DEFENSIVE > DEAUTH WATCH", "DEAUTH WATCH",
                        hb_deauth_state_name(st));
    s_page = pg.page;
    hb_sheet_say_note(sent);
    /* The row the page reserved is drawn here, not left as a gap: Q15 found this page reserving hb_sheet_say_h() and
     * drawing nothing in it, so the sentence about the channel sat in the stored text and never reached the panel.
     * Same place and size as the Wi-Fi page's band - the reserved row, measured up from where the body starts. */
    {
        const int16_t band_h = (int16_t)hb_sheet_say_h();
        lv_obj_t *bl = hb_label(pg.page, sent, HB_C_TXT2, hb_font_for_cell(5));
        lv_label_set_long_mode(bl, LV_LABEL_LONG_WRAP);
        lv_obj_set_pos(bl, 5, (lv_coord_t)(pg.body_y - band_h));
        lv_obj_set_size(bl, (lv_coord_t)(W - 10), band_h);
        lv_obj_set_style_pad_left(bl, 2, 0);
        lv_obj_set_style_pad_top(bl, 1, 0);
    }

    snprintf(b, sizeof(b), "%u", (unsigned)s_win.chan);
    hb_sheet_row_static(pg.body, "Channel", "the receiver's, not a sweep", b, HB_C_TXT2, false);

    snprintf(b, sizeof(b), "%lu", (unsigned long)hb_deauth_count_deauth(&s_win, t));
    hb_sheet_row_static(pg.body, "Deauth", "subtype 12 in the window", b, HB_C_TXT, false);

    snprintf(b, sizeof(b), "%lu", (unsigned long)(hb_deauth_count(&s_win, t) - hb_deauth_count_deauth(&s_win, t)));
    hb_sheet_row_static(pg.body, "Disassoc", "subtype 10, counted apart", b, HB_C_TXT, false);

    snprintf(b, sizeof(b), "%lu / %lu", (unsigned long)hb_deauth_count_bcast(&s_win, t),
             (unsigned long)hb_deauth_count_target(&s_win, t));
    hb_sheet_row_static(pg.body, "Broadcast / targeted", "address 1 of each frame", b, HB_C_TXT2, false);

    snprintf(b, sizeof(b), "%lu", (unsigned long)hb_deauth_count_prot(&s_win, t));
    hb_sheet_row_static(pg.body, "Protected", "802.11w: an attempt clients ignore", b, HB_C_TXT2, false);

    {
        uint8_t code = 0;
        uint32_t n = 0;
        if (hb_deauth_reason_top(&s_win, t, &code, &n)) snprintf(b, sizeof(b), "%u (%lu)", (unsigned)code, (unsigned long)n);
        else snprintf(b, sizeof(b), "--");
        hb_sheet_row_static(pg.body, "Reason", "the most frequent code in the window", b, HB_C_TXT2, false);
    }

    {
        const hb_sev_t sev = hb_deauth_held(&s_win, t);
        const char *word = sev == HB_SEV_ALERT ? "ALERT" : sev == HB_SEV_WATCH ? "WATCH" : "none";
        const uint32_t col = sev == HB_SEV_ALERT ? HB_C_DANGER : sev == HB_SEV_WATCH ? HB_C_WARN : HB_C_TXT2;
        hb_sheet_row_static(pg.body, "Held severity", "the highest rate the window supported", word, col, false);
    }

    if (hb_deauth_tx_dropped(&s_win)) {
        snprintf(b, sizeof(b), "%lu not kept", (unsigned long)hb_deauth_tx_dropped(&s_win));
        hb_sheet_row_static(pg.body, "Transmitters", "more than the list holds", b, HB_C_WARN, false);
    }

    /* The permanent sentence for this board, in every state: it does not move between them, because a person reading
     * one state must not have to read the others to know what the radio covers. */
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
    hb_deauth_tick(&s_win, now_ms());
    /* The page is rebuilt rather than patched: the state word, the sentence and the severity are one reading of one
     * window, and a page that updated some of them would be able to show a state beside another state's numbers. */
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
    .id = "deauth", .name = "Deauth watch", .summary = "Deauthentication floods, heard and counted",
    .cat = HB_CAT_DEFENCE, .perms = 0, .icon = "shield",
    .start = start_watch, .stop = stop_watch, .view = view,
};

hb_result_t hb_app_deauth_register(void) { return hb_app_register(&APP); }
