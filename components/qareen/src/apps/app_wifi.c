#include <stdlib.h>
#include "hb_apps.h"
#include "hb_perm.h"
#include "hb_hal.h"
#include "hb_effect_id.h"
#include "hb_task.h"
#include "hb_app.h"
#include "hb_scanwin.h"
#include "hb_log.h"
#include "hb_netmgr.h"
#include "hb_toolkit.h"
#include "hb_appbox.h"
#include "hb_theme.h"
#include "hb_screens.h"
#include "hb_ui.h"
#include <stdio.h>
#include <string.h>

/* Wi-Fi Lab, built on the app box. This is the many-options case: ten rows, a
 * content region that carries the access point list and the channel chart, and
 * a surface that has to say how much of itself is out of view on a 135 px
 * board. Every option below does something real; the two that cannot be done
 * here say so on their own row instead of being drawn as if they worked. */

static hb_task_t s_task;
/* Q407: a lease, not a name. See hb_hal.h. */
static hb_lease_t s_lease;
static bool s_held;
static volatile bool s_dirty, s_busy;
/* Q725: the exit hook reads this. A scan that ran its whole dwell ends normally, and the hook used to
 * call that a crash - the app was restarted under the operator after every completed scan. The hook
 * now notes a crash only for a body that returned without saying what happened to it. */
static volatile bool s_completed;
/* Q401 closed: the stop the operator asked for is a request, not an outcome. The worker clears both when
 * it has actually finished, which is when the lease goes back and the screen may say IDLE. */
static volatile bool s_stopping, s_shown_busy;
static bool s_scan_progress_footer;
static lv_obj_t *s_box, *s_list, *s_bars, *s_chart_row;
static lv_timer_t *s_poll, *s_auto_timer;
static void refresh(void);
static void show_options(void);
static void show_list(void);
static int s_sel = -1;
static hb_wifi_ap_t s_picked;
static uint8_t s_chan[13];

/* The list as drawn, so a click maps to the access point that was drawn and not
 * to the position it had in a scan that has since been re-sorted. */
static hb_wifi_ap_t s_view[24];
static size_t s_view_n;
/* Q853: when the table behind s_view was filled, in lv_tick milliseconds, 0 for never. The row that prints the count
 * has to print when the count was taken - "6 found" on a page whose last scan was refused is a number with no time on
 * it, and a person reads it as a fresh one. Read from the scan that filled the table, never from the clock at draw
 * time, or it would say "now" forever. */
static uint32_t s_scan_at;

/* The refusal a scan can produce, in the footer's two forms. The short form is written out, not cut from the long
 * one: a refusal that ends in dots looks like it said something, and a panel whose sentence does not fit prints the
 * short form instead (item 9b, decision 2026-12-12). */
static char s_refuse_wide[64];
/* Precedence, defined rather than raced: every press that answers a person bumps s_press_seq, and a refusal records the
 * sequence it was recorded under. tick() draws the refusal only when no press has answered since - so the press that
 * started the scan is overruled by the refusal it produced, and a press that answers after the refusal wins. One rule,
 * two writers, no ordering to get lucky about. */
static volatile unsigned s_press_seq, s_refuse_seq;
/* The short form names the holder, not the fact: "radio busy" tells a person it cannot, "held by defense" tells them
 * what to do about it. Dynamic for the same reason the wide form is - the owner is the app that has the radio. */
static char s_refuse_narrow[40];
static volatile bool s_refuse_pending, s_refuse_busy;

static uint8_t s_sort;   /* 0 RSSI, 1 SSID, 2 channel */
static uint8_t s_show;   /* 0 all, 1 open only, 2 secured only */
static uint8_t s_dwell;  /* 0 3 s, 1 6 s, 2 12 s */
static uint8_t s_auto;   /* 0 off, 1 15 s, 2 60 s */
static bool s_chart_on = true;

/* Which surface the box is showing. The options and the access point list cannot
 * share a 240 px panel without starving the options to two rows of ten, so the
 * list lives behind the Results row and the box shows one of them at a time. */
static uint8_t s_mode;   /* 0 options, 1 access point list */
/* Q422 closed: what this page may say about the radio, derived from the radio's mode rather than written once. A monitor
 * scan transmits nothing; a join associates and transmits. The page said "RX ONLY" and "nothing sent" in
 * both states, over a Join option that associates - a sentence the device could not support, next to the control
 * that falsified it. */
/* Q789: the page's own words for the two things the harness expects of it. */
static const char *const WIFI_SCAN_ROW = "Scan";
static const char *const WIFI_MODE_PASSIVE = "RX ONLY";
static const char *mode_chip(void) { return hb_netmgr_joined() ? "STA" : WIFI_MODE_PASSIVE; }
#ifdef HB_HOST_BUILD
const char *hb_app_wifi_scan_row(void) { return WIFI_SCAN_ROW; }
const char *hb_app_wifi_mode_chip(void) { return mode_chip(); }
#endif
static uint32_t mode_colour(void) { return hb_netmgr_joined() ? HB_C_OK : HB_C_TXT2; }
static const char *mode_line(void)
{
    return hb_netmgr_joined() ? "Joined: this device transmits." : "Passive scan. Nothing is transmitted.";
}
/* The short form of the same sentence, for the panels where the long one does not fit.
 * It has to keep the fact and drop only the words: "nothing sent" was the
 * short form and it repeated the chip in other words, so the panel with the least
 * room lost "Nothing is transmitted" and kept a restatement of "RX ONLY". A footer
 * earns its line by saying what the chip does not. */
static const char *mode_detail(void) { return hb_netmgr_joined() ? "STA: associated" : "nothing sent"; }
static const char *mode_option(void) { return hb_netmgr_joined() ? "joined (transmits)" : "passive scan"; }

static lv_obj_t *s_body;
static lv_obj_t *s_page;   /* the sheet's networks page, up while the list surface is showing */
static void page_fill(void);
static char s_results[24] = "none yet";

static const uint16_t DWELL_MS[] = { 3000, 6000, 12000 };
static const uint16_t AUTO_MS[] = { 0, 15000, 60000 };
static const char *const SORT_NAME[] = { "RSSI", "SSID", "CH" };
static const char *const SHOW_NAME[] = { "all", "open only", "secured only" };
static const char *const DWELL_NAME[] = { "3 s", "6 s", "12 s" };
static const char *const AUTO_NAME[] = { "off", "15 s", "60 s" };

static void say(const char *text, uint32_t color)
{
    s_press_seq++;
    s_scan_progress_footer = false;
    hb_appbox_set_footer(s_box, text, color);
}

static void say_scan_progress(const char *text, uint32_t color)
{
    say(text, color);
    s_scan_progress_footer = true;
}

// The auth field is the driver's enumeration, not ours. Names for the ones a
// person will meet, and a number for anything else rather than a guess.
static const char *sec_name(uint8_t a)
{
    switch (a) {
    case 0: return "open";
    case 1: return "WEP";
    case 2: return "WPA-PSK";
    case 3: return "WPA2-PSK";
    case 4: return "WPA/WPA2";
    case 5: return "WPA2-ENT";
    case 6: return "WPA3-PSK";
    case 7: return "WPA2/WPA3";
    case 8: return "WPA3-ENT";
    default: return "other";
    }
}

static void show_picked(void)
{
    char b[128];
    snprintf(b, sizeof(b), "%s  ch %u  %d dBm  %s", s_picked.ssid[0] ? s_picked.ssid : "<hidden>",
             s_picked.channel, s_picked.rssi, sec_name(s_picked.auth));
    hb_appbox_set_state(s_box, "SELECTED", HB_C_OK);
    say(b, HB_C_TXT);
}

static void pick_cb(lv_event_t *e)
{
    int i = (int)(intptr_t)lv_event_get_user_data(e);
    if (i < 0 || (size_t)i >= s_view_n) return;
    s_sel = i;
    s_picked = s_view[i];
    show_picked();
    refresh();
}

/* The two things the window loop needs, and the reason the loop lives in core: the stop test and
 * the listening are the only parts that need a task and a radio, and neither needs to be in the
 * loop to be tested. */
static bool task_stop(void *ctx) { return hb_task_should_stop((hb_task_t *)ctx); }

static void task_window(uint32_t ms, void *ctx)
{
    (void)ctx;
    size_t n = 0;
    hb_hal_wifi_scan(ms, &n);
}

/* Q400: a task that ended is not a task that crashed. Asked on the way out, and it reads the
 * cancel flag: a stop the operator asked for raises nothing. */
static void task_exited(hb_task_t *t, void *ctx)
{
    (void)ctx;
    if (!t->cancel && !s_completed) hb_app_note_crash("wifi");
}

static void work(void *arg)
{
    (void)arg;
    s_completed = false;
    const hb_result_t ar = hb_hal_radio_acquire("wifi-lab", HB_RADIO_SCAN, HB_EFFECT_RADIO_RX, 0, &s_lease);
    if (ar != HB_OK) {
        /* Q777: every failure was reported as "radio busy" with the owner's name - and a gate refusal has no owner, so
         * the page said a radio was busy when the truth was that the device would not let it have one, and the reason
         * the gate had already logged was buried under a second line that said the wrong thing. Busy is busy; anything
         * else is named by the code that refused it. */
        if (ar == HB_ERR_BUSY) {
            HB_LOGW("wifi", "radio busy: %s", hb_hal_radio_owner());
            snprintf(s_refuse_wide, sizeof s_refuse_wide, "refused: the radio is held by %s", hb_hal_radio_owner());
            /* 16 characters of owner: the 170x320 footer's box is 146 px and "held by " is 47 of them, so the
             * longest name that still fits whole is about 16. A longer one is cut here rather than elided by the
             * label, because a cut name is still the name and dots are not. */
            snprintf(s_refuse_narrow, sizeof s_refuse_narrow, "held by %.16s", hb_hal_radio_owner());
            s_refuse_busy = true;
        } else {
            const char *why = hb_hal_radio_refusal();
            HB_LOGI("wifi", "%s", why ? why : hb_result_name(ar));
            snprintf(s_refuse_wide, sizeof s_refuse_wide, "refused: %s", why ? why : hb_result_name(ar));
            /* The gate's own short name for the decision it made, not a second table kept here. */
            snprintf(s_refuse_narrow, sizeof s_refuse_narrow, "%s",
                     hb_gate_decision_short((hb_gate_decision_t)hb_hal_radio_refusal_decision()));
            s_refuse_busy = false;
        }
        /* Item 9b: this was a log line and nothing else, so a refused scan redrew the page at IDLE with no reason on
         * it. The work runs on a task and the footer is a widget, so the task records what happened and tick(), which
         * is the UI thread, draws it. */
        s_refuse_pending = true;
        s_refuse_seq = s_press_seq;
        s_dirty = true;
        s_busy = false;
        s_completed = true;
        return;
    }
    s_held = true;
    /* The dwell in windows, asking the cancel flag before each one. It used to be a single call of
     * the whole dwell, so hb_task_cancel() set a flag that was read only after the scan had already
     * finished: a stop button that could not stop anything. */
    hb_scanwin_t w;
    const hb_result_t r = hb_scanwin_run(DWELL_MS[s_dwell], 1000u, task_stop, task_window,
                                         &s_task, &w);
    if (r != HB_OK) HB_LOGW("wifi", "scan loop refused: %s", hb_result_name(r));
    if (w.stopped) HB_LOGI("wifi", "scan stopped after %lu ms of %u", (unsigned long)w.ran_ms,
                           (unsigned)DWELL_MS[s_dwell]);
    /* The worker is the only releaser. The stop button used to release the lease from the UI thread
     * while this function was still inside the scan, and clear the busy flag so a second scan could
     * start over the first: two owners of one lease, which is the shape Q407 was about. */
    if (s_held) { hb_hal_radio_release(&s_lease); s_held = false; }
    s_stopping = false;
    s_dirty = true;
    s_busy = false;
    s_completed = true;
    /* The scan that filled the table, recorded where the table was filled. A refused start returns above this line and
     * leaves the time of the last scan that did run, which is the honest answer to "how old is this count". */
    s_scan_at = lv_tick_get();
}

// Sort and filter are applied to a copy, so the scan result keeps its own order
// and the two options compose without one undoing the other.
static bool keep(const hb_wifi_ap_t *a)
{
    if (s_show == 1) return a->auth == 0;
    if (s_show == 2) return a->auth != 0;
    return true;
}

static int cmp(const void *pa, const void *pb)
{
    const hb_wifi_ap_t *a = (const hb_wifi_ap_t *)pa, *b = (const hb_wifi_ap_t *)pb;
    if (s_sort == 1) return strcmp(a->ssid, b->ssid);
    if (s_sort == 2) return (int)a->channel - (int)b->channel;
    return b->rssi - a->rssi;   // strongest first
}

static void refresh(void)
{
    if (!s_list) return;
    lv_obj_clean(s_list);

    hb_wifi_ap_t aps[24];
    size_t n = hb_hal_wifi_results(aps, 24);
    s_view_n = 0;
    for (size_t i = 0; i < n && s_view_n < 24; i++) if (keep(&aps[i])) s_view[s_view_n++] = aps[i];
    qsort(s_view, s_view_n, sizeof s_view[0], cmp);

    if (s_view_n == 0) {
        hb_app_note(s_list, s_busy ? "Scanning..." : "No access points match this view.",
                    HB_C_TXT2);
    }
    for (size_t i = 0; i < s_view_n; i++) {
        char right[26];
        snprintf(right, sizeof(right), "ch %u   %d dBm", s_view[i].channel, s_view[i].rssi);
        uint32_t col = s_view[i].rssi > -60 ? HB_C_OK : s_view[i].rssi > -75 ? HB_C_WARN : HB_C_DANGER;
        lv_obj_t *row = hb_app_row(s_list, s_view[i].ssid[0] ? s_view[i].ssid : "<hidden>", right, col);
        if (row) {
            lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_add_event_cb(row, pick_cb, LV_EVENT_CLICKED, (void *)(intptr_t)i);
            if ((int)i == s_sel) lv_obj_set_style_bg_color(row, hb_hex(HB_C_BG2), 0);
        }
    }

    /* The box sizes this list to whole rows of the body's content box (hb_appbox_fit_rows): a list cannot
     * round itself against a panel it is not the clipper of, and the height it ends up with is decided by
     * the box's layout, not by this refresh. */
    hb_appbox_fit_rows(s_box);

    // Channel occupancy: how many access points sit on each of the thirteen
    // 2.4 GHz channels, with the selected one in the accent.
    memset(s_chan, 0, sizeof s_chan);
    for (size_t i = 0; i < n; i++) {
        uint8_t ch = aps[i].channel;
        if (ch >= 1 && ch <= 13) s_chan[ch - 1]++;
    }
    if (s_bars)
        hb_bars_set(s_bars, s_chan, 13,
                    (s_sel >= 0 && s_picked.channel >= 1 && s_picked.channel <= 13)
                        ? (int8_t)(s_picked.channel - 1) : -1);

    // With nothing picked, follow the strongest access point in view: the trace
    // is live from the first scan instead of waiting for someone to turn a knob.
    if (s_sel < 0 && s_view_n > 0) {
        s_sel = 0;
        s_picked = s_view[0];
    }
    if (s_view_n > 0 && (size_t)s_sel < s_view_n) s_picked = s_view[s_sel];

    // The options surface carries the count, so a scan that finished while the
    // list was open still says how much it found when the options come back.
    /* Q853: the count carries the time it was taken, and a page that has never scanned says so rather than printing a
     * zero - "0 found" and "never looked" are different facts and this row had one form for both. */
    if (s_scan_at == 0) {
        /* No count at all before a scan: the number has no meaning yet, and a row that shows one invites the reader to
         * wonder what it counts. "0 found" and "never looked" are different facts; so are "6 found" and "nothing has
         * looked yet". */
        snprintf(s_results, sizeof s_results, "no scan yet");
    } else {
        const uint32_t age_s = (uint32_t)((lv_tick_get() - s_scan_at) / 1000u);
        if (age_s < 60u) snprintf(s_results, sizeof s_results, "%u found %us", (unsigned)s_view_n, (unsigned)age_s);
        else if (age_s < 3600u) snprintf(s_results, sizeof s_results, "%u found %um", (unsigned)s_view_n, (unsigned)(age_s / 60u));
        else snprintf(s_results, sizeof s_results, "%u found %uh", (unsigned)s_view_n, (unsigned)(age_s / 3600u));
    }
    if (s_mode == 0) hb_appbox_set_value(s_box, "Results", s_results);
    if (s_page) page_fill();
}

static void poll_cb(lv_timer_t *t)
{
    (void)t;
    /* The box state follows the task, not the button: SCANNING while it runs, STOPPING once a stop
     * has been asked for, and IDLE only after the worker has released the radio and cleared the
     * busy flag. The stop button used to set IDLE itself, one press after a scan it had not
     * stopped. */
    const bool busy = s_busy;
    if (s_box) {
        /* Q422 closed: the chip is the mode, not a constant. A join that lands while the page is open moves it. */
        if (!busy) hb_appbox_set_state(s_box, mode_chip(), mode_colour());
        if (busy) {
            if (!s_shown_busy || s_stopping) {
                hb_appbox_set_state(s_box, s_stopping ? "STOPPING" : "SCANNING", HB_C_WARN);
                s_shown_busy = true;
            }
        } else if (s_shown_busy) {
            /* Q400: how many times this app has ended without being asked to. A second crash leaves
             * it FAILED in the manager, and this is the surface that says so. */
            const uint32_t crashes = hb_app_crashes_for("wifi");
            char st[24];
            if (crashes) snprintf(st, sizeof st, "FAILED x%lu", (unsigned long)crashes);
            hb_appbox_set_state(s_box, crashes ? st : "IDLE", crashes ? HB_C_DANGER : HB_C_TXT2);
            s_shown_busy = false;
        }
    }
    if (!busy && s_scan_progress_footer) {
        s_scan_progress_footer = false;
        if (s_box) hb_appbox_footer2(s_box, mode_line(), mode_detail(), mode_colour());
    }
    if (s_dirty) { s_dirty = false; refresh(); }
    /* Drawn here rather than from the scan task: the footer is a widget and the task is not the UI thread. */
    if (s_refuse_pending && s_refuse_seq == s_press_seq) {
        s_refuse_pending = false;
        if (s_box) {
            hb_appbox_footer2(s_box, s_refuse_wide,
                              s_refuse_narrow, HB_C_WARN);
        }
    }
}

// --- options -------------------------------------------------------------

static void scan_cb(lv_event_t *e)
{
    (void)e;
    if (s_busy) { say_scan_progress("scan already running", HB_C_WARN); return; }
    s_busy = true;
    char b[64];
    snprintf(b, sizeof(b), "scanning for %u s", DWELL_MS[s_dwell] / 1000);
    hb_appbox_set_state(s_box, "SCANNING", HB_C_WARN);
    s_shown_busy = true;
    say_scan_progress(b, HB_C_TXT2);
    /* A refused start used to leave the page SCANNING forever, because the caller
     * set its own busy flag and never read the result (Q12). */
    hb_task_set_exit(&s_task, task_exited, NULL);
    const hb_result_t started = hb_task_start(&s_task, "wifi_scan", work, NULL, 6144, 4);
    if (started != HB_OK) {
        s_busy = false;
        hb_appbox_set_state(s_box, "IDLE", HB_C_TXT2);
        /* UI-COPY-01: "a scan is already running" was elided to "a scan is already runn..." on three of the five
         * boards, because the strip note is one line and shares its width with the clock and the SIM tag. The same
         * fact in the words this file already uses four lines above fits every panel. */
        say(started == HB_ERR_STATE ? "scan already running" : "no memory for the scan task",
            HB_C_WARN);
    }
}

static void join_cb(lv_event_t *e)
{
    (void)e;
    if (s_sel < 0) { say("pick an access point", HB_C_WARN); return; }
    if (s_picked.auth != 0) {
        // There is no keyboard on this board, so a key is typed at the console and
        // the screen says exactly that instead of opening a dead dialog.
        char b[96];
        snprintf(b, sizeof(b), "%s needs a key: console 'join <ssid> <pass>'", s_picked.ssid);
        say(b, HB_C_WARN);
        return;
    }
    /* Q422 closed: the access point picked, by BSSID. Joining by SSID alone let the driver choose, so the AP whose signal,
     * channel and security the person was reading was not necessarily the AP they associated with. */
    hb_result_t r = hb_netmgr_join_bssid(s_picked.ssid, NULL, s_picked.bssid);
    char b[80];
    if (r == HB_OK)
        snprintf(b, sizeof(b), "joining %s %02x:%02x:%02x:%02x:%02x:%02x", s_picked.ssid,
                 s_picked.bssid[0], s_picked.bssid[1], s_picked.bssid[2],
                 s_picked.bssid[3], s_picked.bssid[4], s_picked.bssid[5]);
    else snprintf(b, sizeof(b), "cannot join %s (%d)", s_picked.ssid, (int)r);
    say(b, r == HB_OK ? HB_C_OK : HB_C_WARN);
}

static void stop_cb(lv_event_t *e)
{
    (void)e;
    if (!s_busy) { say("nothing to stop", HB_C_TXT2); return; }
    /* A request, not a result. The lease stays held until the worker leaves its window and releases
     * it, and the screen says STOPPING until then, because "scan stopped" was a sentence the page
     * could not support while the radio was still listening. */
    hb_task_cancel(&s_task);
    s_stopping = true;
    hb_appbox_set_state(s_box, "STOPPING", HB_C_WARN);
    say_scan_progress("stopping: radio released when the scan ends", HB_C_TXT2);
}

static void auto_cb(lv_timer_t *t)
{
    (void)t;
    if (!s_busy) scan_cb(NULL);
}

static void auto_arm(void)
{
    if (s_auto == 0) {
        if (s_auto_timer) { lv_timer_delete(s_auto_timer); s_auto_timer = NULL; }
        return;
    }
    if (!s_auto_timer) {
        s_auto_timer = lv_timer_create(auto_cb, AUTO_MS[s_auto], NULL);
        return;
    }
    lv_timer_set_period(s_auto_timer, AUTO_MS[s_auto]);
}

static void cycle_cb(lv_event_t *e)
{
    uint8_t *v = (uint8_t *)lv_event_get_user_data(e);
    const char *key = NULL;
    const char *val = NULL;
    if (!v) return;
    if (v == &s_sort)  { s_sort = (uint8_t)((s_sort + 1) % 3);   key = "Sort";  val = SORT_NAME[s_sort]; }
    if (v == &s_show)  { s_show = (uint8_t)((s_show + 1) % 3);   key = "Show";  val = SHOW_NAME[s_show]; }
    if (v == &s_dwell) { s_dwell = (uint8_t)((s_dwell + 1) % 3); key = "Dwell"; val = DWELL_NAME[s_dwell]; }
    if (v == &s_auto)  { s_auto = (uint8_t)((s_auto + 1) % 3);   key = "Auto";  val = AUTO_NAME[s_auto]; }
    if (key) hb_appbox_set_value(s_box, key, val);
    if (v == &s_auto) auto_arm();
    s_sel = -1;
    refresh();
}

static void chart_cb(lv_event_t *e)
{
    (void)e;
    s_chart_on = !s_chart_on;
    if (s_chart_row) {
        if (s_chart_on) lv_obj_clear_flag(s_chart_row, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(s_chart_row, LV_OBJ_FLAG_HIDDEN);
    }
    hb_appbox_set_value(s_box, "Chart", s_chart_on ? "on" : "off");
    hb_appbox_fit_rows(s_box);   /* the chart just took or gave 24 px of the list */
    say(s_chart_on ? "channel chart shown" : "channel chart hidden", HB_C_TXT2);
}

static lv_obj_t *view(lv_obj_t *parent)
{
    /* The scope slot says what this app may touch, which is the permission it declares
     * (HB_PERM_NET_READ, app_wifi.c:517), not what the radio is doing - the mode lives in
     * the state label, which hb_appbox draws on every panel. Passing mode_chip() here drew
     * the same word in two slots on a wide row (Q629, closed). */
    s_box = hb_appbox_begin(parent, hb_perm_name(HB_PERM_NET_READ), "wifi");
    lv_obj_t *body = hb_appbox_body(s_box);

    // The chart sits at the top of the content region and can be switched off
    // from the options surface. Hidden, not deleted: the list keeps the room.
    /* On a short panel the chart is the first thing to go: a 22 px bar strip
     * with the access point list squeezed under it shows neither. The option
     * still exists, so it is a default and not a removal. */
    if (hb_appbox_height(s_box) < 90) s_chart_on = false;

    s_chart_row = lv_obj_create(body);
    lv_obj_remove_style_all(s_chart_row);
    lv_obj_set_size(s_chart_row, lv_pct(100), 22);
    lv_obj_clear_flag(s_chart_row, LV_OBJ_FLAG_SCROLLABLE);
    const lv_coord_t w = lv_display_get_horizontal_resolution(NULL) - 26;
    s_bars = hb_bars(s_chart_row, (uint16_t)(w > 60 ? w : 60), 18);
    lv_obj_align(s_bars, LV_ALIGN_LEFT_MID, 0, 0);
    /* A 22 px chart in a body that only got 20 px is a chart drawn over the
     * list. When the content region is too short for both, the list wins: it
     * carries the scan result, the chart only illustrates it. */
    if (!s_chart_on || lv_obj_get_height(body) < 44)
        lv_obj_add_flag(s_chart_row, LV_OBJ_FLAG_HIDDEN);

    s_list = lv_obj_create(body);
    lv_obj_remove_style_all(s_list);
    lv_obj_set_width(s_list, lv_pct(100));
    lv_obj_set_flex_grow(s_list, 1);
    lv_obj_set_height(s_list, lv_pct(100));
    lv_obj_set_flex_flow(s_list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(s_list, 2, 0);
    lv_obj_set_scroll_dir(s_list, LV_DIR_VER);
    lv_obj_add_flag(s_list, LV_OBJ_FLAG_USER_4);   /* a row list: the box gives it whole rows */

    s_body = body;
    hb_appbox_set_state(s_box, "IDLE", HB_C_TXT2);
    /* Fixture: the state a stop puts the page in until the task has ended has to be a frame
     * somebody looked at, and the harness is the only place that can produce it. */
    /* Fixture: the state a second crash leaves the page in, so the sentence is a frame. */
    if (getenv("HB_WIFI_CRASHED")) hb_appbox_set_state(s_box, "FAILED x2", HB_C_DANGER);
    if (getenv("HB_WIFI_STOPPING")) {
        s_busy = true;
        s_stopping = true;
        s_shown_busy = true;
        hb_appbox_set_state(s_box, "STOPPING", HB_C_WARN);
    }
    show_options();
    /* After show_options(), which sets the page's own footer: the sentence the stop button leaves
     * behind is the one a person reads while the radio is still theirs. */
    if (getenv("HB_WIFI_STOPPING"))
        hb_appbox_set_footer(s_box, "stopping: radio released when the scan ends", HB_C_TXT2);

    s_poll = lv_timer_create(poll_cb, 400, NULL);
    refresh();
    return s_box;
}

static void results_cb(lv_event_t *e)
{
    (void)e;
    show_list();
}

static void back_cb(lv_event_t *e)
{
    (void)e;
    show_options();
}

/* The options surface. Every row is one fact or one control, and the count in the
 * counter says how many are out of view rather than looking like a short list. */
static void show_options(void)
{
    s_mode = 0;
    hb_appbox_body_show(s_box, false);
    const hb_opt_t opts[] = {
        { WIFI_SCAN_ROW, "run",                   HB_OPT_ACTION,  scan_cb,    NULL },
        { "Results", s_results,                    HB_OPT_ACTION,  results_cb, NULL },
        { "Join",    "selected",                   HB_OPT_ACTION,  join_cb,    NULL },
        { "Stop",    "cancel",                     HB_OPT_ACTION,  stop_cb,    NULL },
        { "Sort",    SORT_NAME[s_sort],            HB_OPT_CHOICE,  cycle_cb,   &s_sort },
        { "Show",    SHOW_NAME[s_show],            HB_OPT_CHOICE,  cycle_cb,   &s_show },
        { "Dwell",   DWELL_NAME[s_dwell],          HB_OPT_CHOICE,  cycle_cb,   &s_dwell },
        { "Auto",    AUTO_NAME[s_auto],            HB_OPT_CHOICE,  cycle_cb,   &s_auto },
        { "Chart",   s_chart_on ? "on" : "off",    HB_OPT_TOGGLE,  chart_cb,   NULL },
        { "Band",    "2.4 GHz",                    HB_OPT_READOUT, NULL,       NULL },
        { "Mode",    mode_option(),                HB_OPT_READOUT, NULL,       NULL },
    };
    hb_appbox_options(s_box, opts, (uint8_t)(sizeof opts / sizeof opts[0]));
    s_scan_progress_footer = false;
    hb_appbox_footer2(s_box, mode_line(), mode_detail(), mode_colour());
}

/* ---- the sheet's networks page (docs/DESIGN/sheet/06-wi-fi-networks-found.png) ----
 * Head, the order the list is in, one row per network, BACK as the last row, the three-cell footer. A row
 * carries the name, the channel and security under it, a four-bar strength meter and the reading. A panel
 * too short for two lines in a row draws the same row on one line. Nothing is invented: the channel, the
 * security and the dBm are what the scan returned, and the four bars are the dBm in four steps. */
static void page_back_cb(lv_event_t *e)
{
    (void)e;
    if (s_page) { lv_obj_delete(s_page); s_page = NULL; }
    hb_ui_app_chrome_hide(false);
    if (s_box) {
        lv_obj_clear_flag(s_box, LV_OBJ_FLAG_HIDDEN);
        lv_obj_t *par = lv_obj_get_parent(s_box);
        if (par) lv_obj_add_flag(par, LV_OBJ_FLAG_SCROLLABLE);
    }
    show_options();
}

static void page_pick_cb(lv_event_t *e)
{
    const int i = (int)(intptr_t)lv_event_get_user_data(e);
    if (i < 0 || (size_t)i >= s_view_n) return;
    s_sel = i;
    s_picked = s_view[i];
}

static uint8_t bars_for(int8_t rssi) { return rssi >= -60 ? 4 : rssi >= -70 ? 3 : rssi >= -80 ? 2 : 1; }

/* One row of the networks page, whether it is a network or the pinned BACK: same paint, same border, same
 * focus colour, so the two cannot drift apart. */
static lv_obj_t *page_row(lv_obj_t *parent, lv_coord_t w, int16_t h, bool selected)
{
    lv_obj_t *r = lv_obj_create(parent);
    lv_obj_remove_style_all(r);
    lv_obj_set_size(r, w, h);
    lv_obj_clear_flag(r, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(r, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(r, hb_hex(HB_C_BG2), 0);
    lv_obj_set_style_bg_opa(r, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(r, 4, 0);
    lv_obj_set_style_border_width(r, 1, 0);
    lv_obj_set_style_border_color(r, hb_hex(selected ? HB_C_BLUE : HB_C_LINE), 0);
    lv_obj_set_style_bg_color(r, hb_hex(HB_C_BLUE), LV_STATE_FOCUSED);
    lv_obj_set_style_border_color(r, hb_hex(HB_C_BLUE), LV_STATE_FOCUSED);
    return r;
}

/* A network row that takes focus is brought into the list's view: the list scrolls now, so a focus that moved
 * below the fold would otherwise leave the glass showing the same rows it showed before the turn. */
static void page_row_focus_cb(lv_event_t *e) { lv_obj_scroll_to_view(lv_event_get_target(e), LV_ANIM_OFF); }

static void page_fill(void)
{
    if (!s_page) return;
    lv_obj_clean(s_page);
    lv_obj_update_layout(s_page);
    const int16_t W = (int16_t)lv_obj_get_width(s_page), H = (int16_t)lv_obj_get_height(s_page);
    const lv_font_t *nf = hb_font_for_cell(8), *df = hb_font_for_cell(7);
    const int16_t M = 5, head_h = (int16_t)hb_sheet_head_h(), foot_h = (int16_t)hb_sheet_foot_h();
    hb_sheet_head(s_page, W, 1, "QAREEN > RADIO > WI-FI", "NETWORKS FOUND", NULL, df);
    char sect[40];
    snprintf(sect, sizeof sect, "%s - %u NETWORK%s", s_sort == 0 ? "STRONGEST FIRST" : s_sort == 1 ? "A TO Z" : "BY CHANNEL",
             (unsigned)s_view_n, s_view_n == 1 ? "" : "S");
    lv_obj_t *sl = hb_label(s_page, sect, HB_C_BLUE, df);
    const int16_t sect_y = (int16_t)(head_h + 4);
    lv_obj_set_pos(sl, M, sect_y);
    const int16_t top = (int16_t)(sect_y + df->line_height + 4);
    const int16_t foot_y = (int16_t)(H - foot_h);
    const int16_t area_h = (int16_t)(foot_y - 3 - top);
    /* The list's rows are pitched for the tallest name face it will draw. A network can be named in Arabic, and the
     * Arabic face is 24 px of line where the Latin one is 9: a list pitched for Latin drew that name outside its row
     * above and below, and cut it (T2/T13 on the results frame). The pitch is one number for the list because a list of
     * uneven rows is not a list, so one Arabic name pitches the page - and the Latin rows in it keep their own face and
     * simply have more air. */
    const lv_font_t *nface = nf;
    for (size_t i = 0; i < s_view_n; i++) {
        if (hb_text_is_arabic(s_view[i].ssid)) { nface = hb_font_for_text(s_view[i].ssid, nf); break; }
    }
    const int16_t two_h = (int16_t)(nface->line_height + 1 + df->line_height + 2 * 3 + 2);
    const int16_t one_h = (int16_t)(nface->line_height + 3);
    const bool two = area_h >= 3 * (two_h + 2);
    const int16_t row_h = two ? two_h : one_h;
    const int16_t gap = 2;
    const int16_t whole = (int16_t)((area_h + gap) / (row_h + gap));
    /* BACK is the last row of the viewport, not the last row of the list: the list scrolls, so a BACK row inside
     * it goes below the fold on any panel that cannot hold every network, and a back control that is not on the
     * glass is the thing check_back exists to catch. One row is given up to it and the networks scroll above it.
     * On a panel that holds a single row there is nothing to give up, so BACK stays in the list. */
    const bool pin = whole > 1;
    const int16_t net_rows = pin ? (int16_t)(whole - 1) : whole;
    lv_obj_t *list = lv_obj_create(s_page);
    lv_obj_remove_style_all(list);
    lv_obj_set_pos(list, M, top);
    /* The box is one bar wide wider than the rows, with that width as padding: the rows keep exactly the width and
     * the x they had, and the overflow bar lands in the page's right margin, where the sheet draws nothing. Padding
     * the rows themselves would have narrowed them and cut the dBm reading at their right edge. */
    lv_obj_set_size(list, (lv_coord_t)(W - M), (lv_coord_t)(net_rows * (row_h + gap) - gap));
    lv_obj_set_style_pad_right(list, 5, 0);
    lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(list, gap, 0);
    lv_obj_set_scroll_dir(list, LV_DIR_VER);
    /* The sheet draws no overflow state, so the tree's own rule for a scrollable container governs here: a 4 px
     * bar of the dim colour at 70%, and AUTO so it is drawn only when the list really holds more than the panel
     * shows. Recorded as a named exception in docs/DESIGN/sheet/README.md, with that reason. */
    lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_set_style_width(list, 4, LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_color(list, hb_hex(HB_C_TXT2), LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_opa(list, LV_OPA_70, LV_PART_SCROLLBAR);
    lv_obj_set_style_radius(list, 0, LV_PART_SCROLLBAR);
    lv_obj_add_flag(list, LV_OBJ_FLAG_USER_4);
    lv_group_t *grp = hb_ui_group();
    /* BACK is the first row when it cannot be pinned. It used to be the last row of the list on a panel that holds a
     * single row, and a taller pitch - the Arabic name's face makes the row 42 px - left it below the fold, so the frame
     * drew no back control at all and check_back went red on cardputer. First means on the glass, and the networks
     * scroll after it. */
    const bool back_first = !pin;
    for (size_t i = 0; i < (pin ? s_view_n : s_view_n + 1); i++) {
        const bool is_back = !pin && (back_first ? i == 0 : i == s_view_n);
        const size_t ni = back_first ? i - 1 : i;
        lv_obj_t *r = page_row(list, lv_pct(100), row_h, !is_back && ni == (size_t)s_sel);
        const int16_t iw = (int16_t)(W - 2 * M - 2 - 2 * 5);
        if (is_back) {
            lv_obj_t *l = hb_label(r, "BACK", HB_C_TXT, nf);
            lv_obj_set_pos(l, 5, (lv_coord_t)((row_h - 2 - nf->line_height) / 2));
            lv_obj_add_event_cb(r, page_back_cb, LV_EVENT_CLICKED, NULL);
            hb_ui_mark_back(r, "row");
        } else {
            const hb_wifi_ap_t *ap = &s_view[ni];
            char det[32], val[12];
            snprintf(det, sizeof det, "CH %u - %s", (unsigned)ap->channel, sec_name(ap->auth));
            for (char *q = det; *q; q++) if (*q >= 'a' && *q <= 'z') *q = (char)(*q - 32);
            snprintf(val, sizeof val, "%d dBm", (int)ap->rssi);
            const int16_t vw = (int16_t)(hb_text_w(val, df) + 1);
            const int16_t barsw = 14;
            const int16_t right = (int16_t)(vw + 4 + barsw);
            /* A network can be named in Arabic. The row is drawn on the face the string needs and through the path
             * LVGL shapes on, so what the person sees is joined letters rather than isolated ones - the Latin rows are
             * untouched, because hb_font_for_text hands back the face they already had and the formatted path draws a
             * Latin string byte for byte. See docs/ARABIC.md. */
            const char *nm_txt = ap->ssid[0] ? ap->ssid : "<hidden>";
            const lv_font_t *nm_f = hb_font_for_text(nm_txt, nf);
            lv_obj_t *nm = hb_label_shaped(r, nm_txt, HB_C_TXT, nm_f);
            lv_obj_t *dt = hb_label(r, det, HB_C_TXT2, df);
            if (two) {
                const int16_t y0 = (int16_t)((row_h - 2 - (nm_f->line_height + 1 + df->line_height)) / 2);
                lv_obj_set_pos(nm, 5, y0);
                lv_obj_set_size(nm, (lv_coord_t)(iw - right - 3), nm_f->line_height);
                lv_label_set_long_mode(nm, LV_LABEL_LONG_DOT);
                lv_obj_set_pos(dt, 5, (lv_coord_t)(y0 + nm_f->line_height + 1));
                lv_obj_set_size(dt, (lv_coord_t)(iw - right - 3), df->line_height);
                lv_label_set_long_mode(dt, LV_LABEL_LONG_DOT);
            } else {
                const int16_t dw = (int16_t)(hb_text_w(det, df) + 1);
                const int16_t nw_max = (int16_t)(iw - right - dw - 12);
                const int16_t nw = (int16_t)(hb_text_w(nm_txt, nm_f) + 1);
                const int16_t use = nw < nw_max ? nw : nw_max;
                lv_obj_set_pos(nm, 5, (lv_coord_t)((row_h - 2 - nm_f->line_height) / 2));
                lv_obj_set_size(nm, use, nm_f->line_height);
                lv_label_set_long_mode(nm, LV_LABEL_LONG_DOT);
                lv_obj_set_pos(dt, (lv_coord_t)(5 + use + 6), (lv_coord_t)((row_h - 2 - df->line_height) / 2));
                lv_obj_set_size(dt, dw, df->line_height);
            }
            lv_obj_t *vl = hb_label(r, val, HB_C_TXT2, df);
            lv_obj_set_pos(vl, (lv_coord_t)(iw + 5 - vw), (lv_coord_t)((row_h - 2 - df->line_height) / 2));
            const uint8_t nb = bars_for(ap->rssi);
            for (uint8_t k = 0; k < 4; k++) {
                lv_obj_t *b = lv_obj_create(r);
                lv_obj_remove_style_all(b);
                const int16_t bh = (int16_t)(3 + 2 * k);
                lv_obj_set_size(b, 2, bh);
                lv_obj_clear_flag(b, LV_OBJ_FLAG_CLICKABLE);
                lv_obj_set_pos(b, (lv_coord_t)(iw + 5 - right + k * 3), (lv_coord_t)((row_h - 2 + 9) / 2 - bh));
                lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
                lv_obj_set_style_bg_color(b, hb_hex(k < nb ? HB_C_OK : HB_C_LINE), 0);
            }
            lv_obj_add_event_cb(r, page_pick_cb, LV_EVENT_CLICKED, (void *)(intptr_t)i);
        }
        lv_obj_add_event_cb(r, page_row_focus_cb, LV_EVENT_FOCUSED, NULL);
        if (grp) lv_group_add_obj(grp, r);
    }
    if (pin) {
        lv_obj_t *back = page_row(s_page, (lv_coord_t)(W - 2 * M), row_h, false);
        lv_obj_set_pos(back, M, (lv_coord_t)(top + net_rows * (row_h + gap)));
        lv_obj_t *l = hb_label(back, "BACK", HB_C_TXT, nf);
        lv_obj_set_pos(l, 5, (lv_coord_t)((row_h - 2 - nf->line_height) / 2));
        lv_obj_add_event_cb(back, page_back_cb, LV_EVENT_CLICKED, NULL);
        hb_ui_mark_back(back, "row");
        if (grp) lv_group_add_obj(grp, back);
    }
    const char *acts[3] = { hb_sheet_back_word(), "PRESS SELECT", hb_sheet_turn_word() };
    const uint32_t cols[3] = { HB_C_TXT2, HB_C_BLUE, HB_C_TXT2 };
    hb_sheet_footer(s_page, W, foot_y, acts, cols, 3, df);
}

/* The access point list is the sheet's networks page, built over the box and in place of it. */
/* The shell deletes a hosted page at a transition before this app's stop() runs, so the pointer goes with it. */
static void page_deleted(lv_event_t *e)
{
    if (lv_event_get_target(e) != s_page) return;
    s_page = NULL;
}

static void show_list(void)
{
    if (!s_body || !s_box) return;
    s_mode = 1;
    lv_obj_t *par = lv_obj_get_parent(s_box);
    lv_obj_add_flag(s_box, LV_OBJ_FLAG_HIDDEN);
    /* The page sits over the workspace's padding; the workspace must not grow a scroll bar of its own for it. */
    lv_obj_clear_flag(par, LV_OBJ_FLAG_SCROLLABLE);
    if (s_page) lv_obj_delete(s_page);
    /* The page is a child of the screen, not of the app's workspace: the workspace clips its children to its own
     * box, which starts below the strip, and the sheet's page starts under it. stop() deletes it with the app. */
    hb_ui_app_chrome_hide(true);
    hb_ui_declare_back_place("row");
    /* The networks page is the column's child, not the screen's: same rectangle, one container instead of two
     * (D149). The shell deletes a hosted page at a transition before stop() runs, so the pointer goes with it. */
    s_page = hb_ui_page_begin();
    if (!s_page) return;
    lv_obj_add_event_cb(s_page, page_deleted, LV_EVENT_DELETE, NULL);
    lv_obj_clear_flag(s_page, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(s_page, hb_hex(HB_C_BG), 0);
    lv_obj_set_style_bg_opa(s_page, LV_OPA_COVER, 0);
    refresh();
}

static hb_result_t start(void) { s_dirty = true; return HB_OK; }

static void stop(void)
{
    /* Cancel only: the worker holds the lease and is the one that gives it back, here as on the
     * stop button. Releasing from the page teardown released a radio another thread was using. */
    hb_task_cancel(&s_task);
    if (s_poll) { lv_timer_delete(s_poll); s_poll = NULL; }
    if (s_auto_timer) { lv_timer_delete(s_auto_timer); s_auto_timer = NULL; }
    if (s_page) { lv_obj_delete(s_page); s_page = NULL; hb_ui_app_chrome_hide(false); }
    s_box = s_list = s_bars = s_chart_row = NULL;
    s_body = NULL;
    s_mode = 0;
    s_sel = -1;
}

static const hb_app_t APP = {
    .id = "wifi", .name = "Wi-Fi", .summary = "Discovery, channel and signal analysis",
    .cat = HB_CAT_LAB, .perms = HB_PERM_NET_READ, .icon = "wifi",
    .start = start, .stop = stop, .view = view,
};

void hb_app_wifi_register(void) { hb_app_register(&APP); }
