#include "hb_apps.h"
#include "hb_hal.h"
#include "hb_effect_id.h"
#include "hb_task.h"
#include "hb_app.h"
#include <stdio.h>

// The observer caveat, in the list rather than above it: on a 135 px board it took
// a fixed slice of the page that the device list then had to fit around.
#define BLE_NOTE \
    "Observer scan. Devices are listed as seen, never marked paired or trusted automatically."

static hb_task_t s_task;
/* Q407: the radio is held by a lease, and the owner string is only a label. */
static hb_lease_t s_lease;
static bool s_held;
static volatile bool s_dirty, s_busy;
/* Q725: see app_wifi.c - a scan that finished is not a crash. */
static volatile bool s_completed;
static lv_obj_t *s_list;
static lv_timer_t *s_poll;

/* Q400: a task that ended is not a task that crashed. Asked on the way out, and it reads the
 * cancel flag: a stop the operator asked for raises nothing. */
static void task_exited(hb_task_t *t, void *ctx)
{
    (void)ctx;
    if (!t->cancel && !s_completed) hb_app_note_crash("ble");
}

static void work(void *arg)
{
    (void)arg;
    s_completed = false;
    if (hb_hal_radio_acquire("ble-lab", HB_RADIO_BLE, HB_EFFECT_RADIO_RX, 0, &s_lease) != HB_OK) {
        s_dirty = true;
        s_busy = false;
        s_completed = true;
        return;
    }
    s_held = true;
    size_t n = 0;
    hb_hal_ble_scan(8000, &n);
    if (s_held) { hb_hal_radio_release(&s_lease); s_held = false; }
    s_dirty = true;
    s_busy = false;
    s_completed = true;
}

static void refresh(void)
{
    if (!s_list) return;
    lv_obj_clean(s_list);
    // Re-added on every rebuild: the caveat is part of the list, not decoration.
    hb_app_note(s_list, BLE_NOTE, HB_C_TXT2);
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
    // The result is read: a refused start used to leave the page scanning forever,
    // because the app set its own flag and never asked whether the task existed
    // (Q12).
    hb_task_set_exit(&s_task, task_exited, NULL);
    if (hb_task_start(&s_task, "ble_scan", work, NULL, 6144, 4) != HB_OK) s_busy = false;
}

static lv_obj_t *view(lv_obj_t *parent)
{
    // Heights come from the region the page will get (D93): the list takes what the
    // button bar leaves and scrolls inside it. The caveat lives in the list, where
    // it scrolls with the devices, instead of holding a fixed slice of a 135 px
    // board that the list then had to fit around.
    lv_obj_t *bar = hb_app_bar(parent);
    hb_button(bar, "SCAN", HB_C_BLUE, scan_cb, NULL);
    lv_obj_update_layout(bar);
    /* Q537: the bar's own rule, asked of every page that builds one. It ran on this page only while it was
     * called from one file, so a bar that did not fit shipped on every other page and no gate could see it. */
    hb_app_bar_check(bar);
    const int body_h = hb_app_body_for((int)lv_obj_get_height(bar));
    lv_obj_t *p = hb_app_panel(parent, "BLE DEVICES", body_h);
    lv_obj_t *body = hb_app_body_h(p, body_h);
    lv_obj_set_style_pad_row(body, 2, 0);
    s_list = body;
    lv_obj_move_to_index(p, 0);
    s_poll = lv_timer_create(poll_cb, 400, NULL);
    refresh();
    hb_app_body_fit(body);
    return body;
}

static void stop(void)
{
    /* Cancel only, here as in Wi-Fi Lab: the worker holds the lease and is the one that gives it
     * back. Releasing from the page teardown released a radio the worker was still using, and it
     * made "the worker is the only releaser" a sentence about two functions. */
    hb_task_cancel(&s_task);
    if (s_poll) { lv_timer_del(s_poll); s_poll = NULL; }
}

static const hb_app_t APP = {
    .id = "ble", .name = "BLE Lab", .summary = "Nearby BLE advertisers and their signal strength",
    .cat = HB_CAT_LAB, .perms = HB_PERM_NET_READ, .icon = "ble",
    .stop = stop, .view = view,
};

void hb_app_ble_register(void) { hb_app_register(&APP); }
