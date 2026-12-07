#include "hb_apps.h"
#include "hb_hal.h"
#include "hb_task.h"
#include <stdio.h>

static hb_task_t s_task;
static volatile bool s_dirty, s_busy;
static lv_obj_t *s_list;
static lv_timer_t *s_poll;

static void work(void *arg)
{
    (void)arg;
    if (hb_hal_radio_acquire("ble-lab", HB_RADIO_SCAN) != HB_OK) {
        s_dirty = true;
        s_busy = false;
        return;
    }
    size_t n = 0;
    hb_hal_ble_scan(8000, &n);
    hb_hal_radio_release("ble-lab");
    s_dirty = true;
    s_busy = false;
}

static void refresh(void)
{
    if (!s_list) return;
    lv_obj_clean(s_list);
    hb_ble_dev_t d[24];
    size_t n = hb_hal_ble_results(d, 24);
    if (!n) { hb_app_note(s_list, s_busy ? "Scanning..." : "No devices seen yet.", HB_C_TXT2); return; }
    for (size_t i = 0; i < n; i++) {
        char name[32], right[26];
        snprintf(name, sizeof(name), "%.23s", d[i].name[0] ? d[i].name : "unknown device");
        snprintf(right, sizeof(right), "%02X:%02X:%02X  %d", d[i].addr[0], d[i].addr[1], d[i].addr[2], d[i].rssi);
        hb_app_row(s_list, name, right, d[i].rssi > -65 ? HB_C_OK : HB_C_TXT2);
    }
}

static void poll_cb(lv_timer_t *t) { (void)t; if (s_dirty) { s_dirty = false; refresh(); } }

static void scan_cb(lv_event_t *e)
{
    (void)e;
    if (s_busy) return;
    s_busy = true;
    hb_task_start(&s_task, "ble_scan", work, NULL, 6144, 4);
}

static lv_obj_t *view(lv_obj_t *parent)
{
    // Heights come from the region the page will get (D93), not from numbers
    // measured on one board: the list takes what is left after the title, the
    // note under it and the button bar, and scrolls inside that.
    const int region = hb_app_region_h();
    const int note_h = 2 * hb_fonts()->f_xs->line_height + 4;
    const int bar_h = hb_fonts()->f_sm->line_height + 16;
    const int body_h = region - note_h - bar_h - 20;
    lv_obj_t *p = hb_app_panel(parent, "BLE DEVICES", body_h);
    lv_obj_t *body = hb_app_body_h(p, body_h);
    lv_obj_set_style_pad_row(body, 2, 0);
    s_list = body;
    hb_app_note(parent, "Observer scan. Devices are listed as seen, never marked paired or trusted automatically.",
                HB_C_TXT2);
    lv_obj_t *bar = hb_app_panel(parent, NULL, 44);
    lv_obj_set_flex_flow(bar, LV_FLEX_FLOW_ROW);
    hb_button(bar, "SCAN", HB_C_BLUE, scan_cb, NULL);
    s_poll = lv_timer_create(poll_cb, 400, NULL);
    refresh();
    hb_app_body_fit(body);
    return body;
}

static void stop(void)
{
    hb_task_cancel(&s_task);
    hb_hal_radio_release("ble-lab");
    if (s_poll) { lv_timer_del(s_poll); s_poll = NULL; }
}

static const hb_app_t APP = {
    .id = "ble", .name = "BLE Lab", .summary = "BLE discovery and advertised services",
    .cat = HB_CAT_LAB, .perms = HB_PERM_NET_READ, .icon = "ble",
    .stop = stop, .view = view,
};

void hb_app_ble_register(void) { hb_app_register(&APP); }
