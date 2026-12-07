#include "hb_apps.h"
#include "hb_hal.h"
#include "hb_task.h"
#include "hb_log.h"
#include <stdio.h>

static hb_task_t s_task;
static volatile bool s_dirty, s_busy;
static lv_obj_t *s_list, *s_meta;
static lv_timer_t *s_poll;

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
        hb_app_row(s_list, aps[i].ssid[0] ? aps[i].ssid : "<hidden>", right, col);
    }
    if (s_meta) {
        char b[48];
        snprintf(b, sizeof(b), "%u access points, receive only", (unsigned)n);
        lv_label_set_text(s_meta, b);
    }
}

static void poll_cb(lv_timer_t *t) { (void)t; if (s_dirty) { s_dirty = false; refresh(); } }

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
    lv_obj_t *p = hb_app_panel(parent, "ACCESS POINTS", 236);
    lv_obj_t *body = lv_obj_create(p);
    lv_obj_remove_style_all(body);
    lv_obj_set_size(body, lv_pct(100), 196);
    lv_obj_align(body, LV_ALIGN_TOP_LEFT, 0, 20);
    lv_obj_set_flex_flow(body, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(body, 2, 0);
    s_list = body;

    s_meta = hb_app_note(parent, "Passive scan: the radio listens, nothing is transmitted.", HB_C_TXT2);

    lv_obj_t *bar = hb_app_panel(parent, NULL, 44);
    lv_obj_set_flex_flow(bar, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(bar, 8, 0);
    hb_button(bar, "SCAN", HB_C_BLUE, scan_cb, NULL);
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
