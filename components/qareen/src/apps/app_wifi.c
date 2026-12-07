#include "hb_apps.h"
#include "hb_hal.h"
#include "hb_task.h"
#include "hb_log.h"
#include "hb_netmgr.h"
#include "hb_toolkit.h"
#include <stdio.h>

static hb_task_t s_task;
static volatile bool s_dirty, s_busy;
static lv_obj_t *s_list, *s_meta;
static lv_timer_t *s_poll;
static void refresh(void);
static int s_sel = -1;
static lv_obj_t *s_bars, *s_spark;
static uint8_t s_chan[13];
static hb_wifi_ap_t s_picked;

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

static void pick_cb(lv_event_t *e)
{
    int i = (int)(intptr_t)lv_event_get_user_data(e);
    hb_wifi_ap_t aps[24];
    size_t n = hb_hal_wifi_results(aps, 24);
    if (i < 0 || (size_t)i >= n) return;
    s_sel = i;
    s_picked = aps[i];
    if (s_meta) {
        char b[96];
        snprintf(b, sizeof(b), "%s  %02x:%02x:%02x:%02x:%02x:%02x  ch %u  %d dBm  %s",
                 s_picked.ssid, s_picked.bssid[0], s_picked.bssid[1], s_picked.bssid[2],
                 s_picked.bssid[3], s_picked.bssid[4], s_picked.bssid[5],
                 s_picked.channel, s_picked.rssi, sec_name(s_picked.auth));
        lv_label_set_text(s_meta, b);
    }
    refresh();
}

static void work(void *arg)
{
    (void)arg;
    if (hb_hal_radio_acquire("wifi-lab", HB_RADIO_SCAN) != HB_OK) {
        HB_LOGW("wifi", "radio busy: %s", hb_hal_radio_owner());
        s_dirty = true;
        s_busy = false;
        return;
    }
    size_t n = 0;
    hb_hal_wifi_scan(12000, &n);
    hb_hal_radio_release("wifi-lab");
    s_dirty = true;
    s_busy = false;
}

static void refresh(void)
{
    if (!s_list) return;
    lv_obj_clean(s_list);
    hb_wifi_ap_t aps[24];
    size_t n = hb_hal_wifi_results(aps, 24);
    if (n == 0) {
        hb_app_note(s_list, s_busy ? "Scanning..." : "No scan results yet.", HB_C_TXT2);
        return;
    }
    for (size_t i = 0; i < n; i++) {
        char right[26];
        snprintf(right, sizeof(right), "ch %u   %d dBm", aps[i].channel, aps[i].rssi);
        uint32_t col = aps[i].rssi > -60 ? HB_C_OK : aps[i].rssi > -75 ? HB_C_WARN : HB_C_DANGER;
        lv_obj_t *row = hb_app_row(s_list, aps[i].ssid[0] ? aps[i].ssid : "<hidden>", right, col);
        if (row) {
            lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_add_event_cb(row, pick_cb, LV_EVENT_CLICKED, (void *)(intptr_t)i);
            if (i == s_sel) lv_obj_set_style_bg_color(row, hb_hex(HB_C_BG2), 0);
        }
    }
    // Channel occupancy: how many access points sit on each of the thirteen
    // 2.4 GHz channels, with the selected one in the accent.
    memset(s_chan, 0, sizeof s_chan);
    for (size_t i = 0; i < n; i++) {
        uint8_t ch = aps[i].channel;
        if (ch >= 1 && ch <= 13) s_chan[ch - 1]++;
    }
    if (s_bars) hb_bars_set(s_bars, s_chan, 13, (s_sel >= 0 && s_picked.channel >= 1 && s_picked.channel <= 13)
                                                   ? (int8_t)(s_picked.channel - 1) : -1);

    // With nothing picked, follow the strongest access point: the trace is live
    // from the first scan instead of waiting for someone to turn the knob.
    if (s_sel < 0 && n > 0) {
        int best = 0;
        for (size_t i = 1; i < n; i++) if (aps[i].rssi > aps[best].rssi) best = (int)i;
        s_sel = best;
        s_picked = aps[best];
    }

    if (s_meta && s_sel < 0) {
        char b[64];
        snprintf(b, sizeof(b), "%u access points, receive only. Pick one to read its details.", (unsigned)n);
        lv_label_set_text(s_meta, b);
    }
}

static void poll_cb(lv_timer_t *t)
{
    (void)t;
    if (s_dirty) { s_dirty = false; refresh(); }
    // One real sample per poll for the selected access point, matched on its
    // BSSID so a scan that reshuffles the list does not draw another AP's signal.
    if (s_sel >= 0 && s_spark) {
        hb_wifi_ap_t aps[24];
        size_t n = hb_hal_wifi_results(aps, 24);
        for (size_t i = 0; i < n; i++) {
            if (memcmp(aps[i].bssid, s_picked.bssid, 6) == 0) {
                s_picked.rssi = aps[i].rssi;
                hb_spark_push(s_spark, aps[i].rssi);
                break;
            }
        }
    }
}

static void join_cb(lv_event_t *e)
{
    (void)e;
    if (s_sel < 0 || !s_meta) { if (s_meta) lv_label_set_text(s_meta, "pick an access point first"); return; }
    if (s_picked.auth != 0) {
        // There is no keyboard on this board, so a key is typed at the console and
        // the screen says exactly that instead of opening a dead dialog.
        lv_label_set_text_fmt(s_meta, "%s needs a key: console 'join <ssid> <pass>'", s_picked.ssid);
        return;
    }
    hb_result_t r = hb_netmgr_join(s_picked.ssid, NULL);
    if (r == HB_OK) lv_label_set_text_fmt(s_meta, "joining %s", s_picked.ssid);
    else lv_label_set_text_fmt(s_meta, "cannot join %s (%d)", s_picked.ssid, (int)r);
}

static void scan_cb(lv_event_t *e)
{
    (void)e;
    if (s_busy) return;
    s_busy = true;
    if (s_meta) lv_label_set_text(s_meta, "scanning...");
    hb_task_start(&s_task, "wifi_scan", work, NULL, 6144, 4);
}

static void stop_cb(lv_event_t *e)
{
    (void)e;
    hb_task_cancel(&s_task);
    hb_hal_radio_release("wifi-lab");
    s_busy = false;
}

static lv_obj_t *view(lv_obj_t *parent)
{
    lv_obj_t *p = hb_app_panel(parent, "ACCESS POINTS", 148);
    lv_obj_t *body = lv_obj_create(p);
    lv_obj_remove_style_all(body);
    lv_obj_set_size(body, lv_pct(100), 108);
    lv_obj_align(body, LV_ALIGN_TOP_LEFT, 0, 20);
    lv_obj_set_flex_flow(body, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(body, 2, 0);
    s_list = body;

    // The channel view. Bars are counts per channel; the trace under them is the
    // selected access point's signal, one sample per poll, with a fixed scale so
    // the shape means the same thing every time.
    lv_obj_t *cp = hb_app_panel(parent, "CHANNELS 1-13  /  SELECTED SIGNAL", 132);
    s_bars = hb_bars(cp, 700, 46);
    lv_obj_align(s_bars, LV_ALIGN_TOP_LEFT, 0, 18);
    s_spark = hb_spark(cp, 700, 34, -100, -30);
    lv_obj_align(s_spark, LV_ALIGN_TOP_LEFT, 0, 70);

    s_meta = hb_app_note(parent, "Passive scan: the radio listens, nothing is transmitted.", HB_C_TXT2);

    lv_obj_t *bar = hb_app_panel(parent, NULL, 44);
    lv_obj_set_flex_flow(bar, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(bar, 8, 0);
    hb_button(bar, "SCAN", HB_C_BLUE, scan_cb, NULL);
    hb_button(bar, "JOIN", HB_C_OK, join_cb, NULL);
    hb_button(bar, "STOP", HB_C_TXT2, stop_cb, NULL);

    s_poll = lv_timer_create(poll_cb, 400, NULL);
    refresh();
    return body;
}

static hb_result_t start(void) { s_dirty = true; return HB_OK; }
static void stop(void)
{
    hb_task_cancel(&s_task);
    hb_hal_radio_release("wifi-lab");
    if (s_poll) { lv_timer_del(s_poll); s_poll = NULL; }
}

static const hb_app_t APP = {
    .id = "wifi", .name = "Wi-Fi Lab", .summary = "Discovery, channel and signal analysis",
    .cat = HB_CAT_LAB, .perms = HB_PERM_NET_READ, .icon = "wifi",
    .start = start, .stop = stop, .view = view,
};

void hb_app_wifi_register(void) { hb_app_register(&APP); }
