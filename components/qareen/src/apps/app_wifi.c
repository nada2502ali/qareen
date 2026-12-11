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
static const char *mode_chip(void) { return hb_netmgr_joined() ? "STA" : "RX ONLY"; }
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
static char s_results[24] = "none yet";

static const uint16_t DWELL_MS[] = { 3000, 6000, 12000 };
static const uint16_t AUTO_MS[] = { 0, 15000, 60000 };
static const char *const SORT_NAME[] = { "RSSI", "SSID", "CH" };
static const char *const SHOW_NAME[] = { "all", "open only", "secured only" };
static const char *const DWELL_NAME[] = { "3 s", "6 s", "12 s" };
static const char *const AUTO_NAME[] = { "off", "15 s", "60 s" };

static void say(const char *text, uint32_t color)
{
    hb_appbox_set_footer(s_box, text, color);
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
    if (hb_hal_radio_acquire("wifi-lab", HB_RADIO_SCAN, HB_EFFECT_RADIO_RX, 0, &s_lease) != HB_OK) {
        HB_LOGW("wifi", "radio busy: %s", hb_hal_radio_owner());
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
    snprintf(s_results, sizeof s_results, "%u found", (unsigned)s_view_n);
    if (s_mode == 0) hb_appbox_set_value(s_box, "Results", s_results);
}

static void poll_cb(lv_timer_t *t)
{
    (void)t;
    /* The box state follows the task, not the button: SCANNING while it runs, STOPPING once a stop
     * has been asked for, and IDLE only after the worker has released the radio and cleared the
     * busy flag. The stop button used to set IDLE itself, one press after a scan it had not
     * stopped. */
    if (s_box) {
        /* Q422 closed: the chip is the mode, not a constant. A join that lands while the page is open moves it. */
        if (!s_busy) hb_appbox_set_state(s_box, mode_chip(), mode_colour());
        if (s_busy) {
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
    if (s_dirty) { s_dirty = false; refresh(); }
}

// --- options -------------------------------------------------------------

static void scan_cb(lv_event_t *e)
{
    (void)e;
    if (s_busy) { say("scan already running", HB_C_WARN); return; }
    s_busy = true;
    char b[64];
    snprintf(b, sizeof(b), "scanning for %u s", DWELL_MS[s_dwell] / 1000);
    hb_appbox_set_state(s_box, "SCANNING", HB_C_WARN);
    s_shown_busy = true;
    say(b, HB_C_TXT2);
    /* A refused start used to leave the page SCANNING forever, because the caller
     * set its own busy flag and never read the result (Q12). */
    hb_task_set_exit(&s_task, task_exited, NULL);
    const hb_result_t started = hb_task_start(&s_task, "wifi_scan", work, NULL, 6144, 4);
    if (started != HB_OK) {
        s_busy = false;
        hb_appbox_set_state(s_box, "IDLE", HB_C_TXT2);
        say(started == HB_ERR_STATE ? "a scan is already running" : "no memory for the scan task",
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
    say("stopping: radio released when the scan ends", HB_C_TXT2);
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
        { "Scan",    "run",                        HB_OPT_ACTION,  scan_cb,    NULL },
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
    hb_appbox_footer2(s_box, mode_line(), mode_detail(), mode_colour());
}

/* The access point list, with the whole content region to itself. One row, so the
 * list gets the room rather than sharing it with nine options it does not need. */
static void show_list(void)
{
    if (!s_body) return;
    s_mode = 1;
    hb_appbox_body_show(s_box, true);
    const hb_opt_t opts[] = {
        { "Back", "options", HB_OPT_ACTION, back_cb, NULL },
    };
    hb_appbox_options(s_box, opts, 1);
    hb_appbox_footer2(s_box, "Access points from the last scan.", "Last scan results", HB_C_TXT2);
    /* The chart needs a content region tall enough for a bar strip and a list.
     * When the swap leaves it short, the list wins: it carries the scan. */
    lv_obj_update_layout(s_box);
    if (s_chart_row) {
        if (s_chart_on && lv_obj_get_height(s_body) >= 44) lv_obj_clear_flag(s_chart_row, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(s_chart_row, LV_OBJ_FLAG_HIDDEN);
    }
    /* After the chart, not before: showing the chart takes 24 px off the list, and a fit that ran while it
     * was hidden hands the list a height the panel no longer has. */
    hb_appbox_fit_rows(s_box);
}

static hb_result_t start(void) { s_dirty = true; return HB_OK; }

static void stop(void)
{
    /* Cancel only: the worker holds the lease and is the one that gives it back, here as on the
     * stop button. Releasing from the page teardown released a radio another thread was using. */
    hb_task_cancel(&s_task);
    if (s_poll) { lv_timer_delete(s_poll); s_poll = NULL; }
    if (s_auto_timer) { lv_timer_delete(s_auto_timer); s_auto_timer = NULL; }
    s_box = s_list = s_bars = s_chart_row = NULL;
    s_body = NULL;
    s_mode = 0;
    s_sel = -1;
}

static const hb_app_t APP = {
    .id = "wifi", .name = "Wi-Fi Lab", .summary = "Discovery, channel and signal analysis",
    .cat = HB_CAT_LAB, .perms = HB_PERM_NET_READ, .icon = "wifi",
    .start = start, .stop = stop, .view = view,
};

void hb_app_wifi_register(void) { hb_app_register(&APP); }
