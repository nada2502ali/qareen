#include "hb_hal.h"
#include <string.h>
#include <stdlib.h>
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "host/ble_hs.h"
#include "host/util/util.h"
#include "../src/core/hb_log.h"
#include <stdio.h>

#define MAX_BLE 24
static hb_ble_dev_t s_devs[MAX_BLE];
static size_t s_ndev;
static uint8_t s_addr_type;
static volatile bool s_synced, s_done;
static uint32_t s_duration_ms;
/* A9: set only for the duration of a watch. The reports go to the caller instead of the table, because the table keeps
 * one row per address and a flood is the one case where the addresses are the part that does not matter. */
static void (*s_watch_cb)(const uint8_t *, uint8_t, int8_t, const uint8_t[6]);

static void store_dev(const uint8_t *addr, uint8_t type, int8_t rssi, const uint8_t *data, uint8_t len)
{
    if (s_ndev >= MAX_BLE) return;
    for (size_t i = 0; i < s_ndev; i++)
        if (memcmp(s_devs[i].addr, addr, 6) == 0) {
            s_devs[i].rssi = rssi;
            /* A6: the advertisement is parsed again rather than kept from the first sighting, because the two kinds
             * differ - an advertisement carries the service UUIDs and the manufacturer data, a scan response carries
             * the name - and keeping the first would make the fields depend on which arrived first. */
            hb_ble_adv_parse(data, len, &s_devs[i].adv);
            return;
        }
    hb_ble_dev_t *d = &s_devs[s_ndev++];
    memcpy(d->addr, addr, 6);
    d->addr_type = type;
    d->rssi = rssi;
    /* A6: the advertisement is parsed in core, under the same bounds this function used to apply inline. The name
     * is one of the fields it fills; the company identifier, the service UUIDs and Apple's type octet are the others. */
    hb_ble_adv_parse(data, len, &d->adv);
}

static int disc_cb(struct ble_gap_event *event, void *arg)
{
    (void)arg;
    if (event->type == BLE_GAP_EVENT_DISC) {
        struct ble_gap_disc_desc *d = &event->disc;
        if (s_watch_cb) s_watch_cb(d->data, d->length_data, d->rssi, d->addr.val);
        else store_dev(d->addr.val, d->addr.type, d->rssi, d->data, d->length_data);
    } else if (event->type == BLE_GAP_EVENT_DISC_COMPLETE) {
        s_done = true;
    }
    return 0;
}

static void on_sync(void)
{
    if (ble_hs_util_ensure_addr(0) == 0) ble_hs_id_infer_auto(0, &s_addr_type);
    s_synced = true;
}

static void on_reset(int reason) { (void)reason; s_synced = false; }
static void host_task(void *param) { (void)param; nimble_port_run(); nimble_port_freertos_deinit(); }

bool hb_hal_ble_present(void) { return true; }

static hb_result_t ensure_synced(void)
{
    if (s_synced) return HB_OK;
    if (nimble_port_init() != ESP_OK) return HB_ERR_NO_HW;
    ble_hs_cfg.sync_cb = on_sync;
    ble_hs_cfg.reset_cb = on_reset;
    nimble_port_freertos_init(host_task);
    for (int i = 0; i < 300 && !s_synced; i++) vTaskDelay(pdMS_TO_TICKS(10));
    if (!s_synced) { HB_LOGE("ble", "host did not sync"); return HB_ERR; }
    return HB_OK;
}

/* A9: the same passive scan as hb_hal_ble_scan, with one difference that is the whole point of it: duplicates are not
 * filtered. The scan above asks the controller to drop a repeat sighting of an address, which is right for a list and
 * wrong for a rate - an address that emits two hundred advertisements a second is one row there and one report here. */
hb_result_t hb_hal_ble_watch(void (*cb)(const uint8_t *, uint8_t, int8_t, const uint8_t[6]), uint32_t ms,
                             uint32_t *scanned_ms)
{
    if (scanned_ms) *scanned_ms = 0;
    if (!cb) return HB_ERR;
    hb_result_t r = ensure_synced();
    if (r != HB_OK) return r;
    s_done = false;
    s_watch_cb = cb;
    struct ble_gap_disc_params p = {
        .passive = 1, .filter_duplicates = 0, .itvl = 0x10, .window = 0x10,
    };
    int rc = ble_gap_disc(s_addr_type, (int16_t)(ms / 10), &p, disc_cb, NULL);
    if (rc != 0) { s_watch_cb = NULL; HB_LOGE("ble", "watch start rc=%d", rc); return HB_ERR; }
    uint32_t t = 0;
    for (; t < ms + 500 && !s_done; t += 20) vTaskDelay(pdMS_TO_TICKS(20));
    ble_gap_disc_cancel();
    s_watch_cb = NULL;
    /* The time the radio was actually scanning, measured rather than assumed: the scan is asked for ms and can end
     * early or be cut short by the radio being needed elsewhere, and a page that divided by the asked-for window would
     * report a duty the radio never ran at. */
    if (scanned_ms) *scanned_ms = t < ms ? t : ms;
    return HB_OK;
}

hb_result_t hb_hal_ble_scan(uint32_t ms, size_t *count)
{
    if (count) *count = 0;
    s_ndev = 0;
    s_done = false;
    {
        hb_result_t r = ensure_synced();
        if (r != HB_OK) return r;
    }
    /* Passive for the same reason as the Wi-Fi scan: an active BLE scan sends
     * SCAN_REQ, which is a transmission on a radio. The cost is that a device
     * which only ever answers a scan request is not discovered, and that cost is
     * written down rather than paid quietly. */
    struct ble_gap_disc_params p = {
        .passive = 1, .filter_duplicates = 1, .itvl = 0x10, .window = 0x10,
    };
    s_duration_ms = ms;
    int rc = ble_gap_disc(s_addr_type, (int16_t)(ms / 10), &p, disc_cb, NULL);
    if (rc != 0) { HB_LOGE("ble", "disc start rc=%d", rc); return HB_ERR; }
    for (uint32_t t = 0; t < ms + 500 && !s_done; t += 20) vTaskDelay(pdMS_TO_TICKS(20));
    ble_gap_disc_cancel();
    if (count) *count = s_ndev;
    HB_LOGI("ble", "scan complete: %u devices", (unsigned)s_ndev);
    return HB_OK;
}

size_t hb_hal_ble_results(hb_ble_dev_t *out, size_t max)
{
    size_t n = s_ndev < max ? s_ndev : max;
    if (out) memcpy(out, s_devs, n * sizeof(hb_ble_dev_t));
    return n;
}
