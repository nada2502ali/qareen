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

static void store_dev(const uint8_t *addr, uint8_t type, int8_t rssi, const uint8_t *data, uint8_t len)
{
    if (s_ndev >= MAX_BLE) return;
    for (size_t i = 0; i < s_ndev; i++)
        if (memcmp(s_devs[i].addr, addr, 6) == 0) {
            s_devs[i].rssi = rssi;
            return;
        }
    hb_ble_dev_t *d = &s_devs[s_ndev++];
    memcpy(d->addr, addr, 6);
    d->addr_type = type;
    d->rssi = rssi;
    d->name[0] = 0;
    /* An advertisement is attacker-controlled: any device in radio range writes
     * these bytes, and the length fields in them are whatever it says. The loop
     * condition only proves i and i+1 are inside len, so an element declaring
     * flen = 200 inside a 31-byte advertisement used to copy 175 bytes of the
     * NimBLE buffer that follows it into the name on screen (Q08).
     * Two bounds: the element has to end inside the advertisement, and the copy
     * is clamped to what is left of it. The walk index is a size_t for the same
     * reason - a uint8_t i wraps when flen is large and the loop never ends. */
    for (size_t i = 0; i + 1 < len;) {
        const uint8_t flen = data[i];
        if (flen == 0) break;
        if (i + (size_t)flen + 1 > len) break;   // the element runs past the end
        const uint8_t ftype = data[i + 1];
        if ((ftype == 0x08 || ftype == 0x09) && flen > 1) {
            size_t n = (size_t)flen - 1;
            const size_t room = len - (i + 2);
            if (n > room) n = room;
            if (n > sizeof(d->name) - 1) n = sizeof(d->name) - 1;
            memcpy(d->name, &data[i + 2], n);
            d->name[n] = 0;
        }
        i += (size_t)flen + 1;
    }
}

static int disc_cb(struct ble_gap_event *event, void *arg)
{
    (void)arg;
    if (event->type == BLE_GAP_EVENT_DISC) {
        struct ble_gap_disc_desc *d = &event->disc;
        store_dev(d->addr.val, d->addr.type, d->rssi, d->data, d->length_data);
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

hb_result_t hb_hal_ble_scan(uint32_t ms, size_t *count)
{
    if (count) *count = 0;
    s_ndev = 0;
    s_done = false;
    if (!s_synced) {
        if (nimble_port_init() != ESP_OK) return HB_ERR_NO_HW;
        ble_hs_cfg.sync_cb = on_sync;
        ble_hs_cfg.reset_cb = on_reset;
        nimble_port_freertos_init(host_task);
        for (int i = 0; i < 300 && !s_synced; i++) vTaskDelay(pdMS_TO_TICKS(10));
        if (!s_synced) { HB_LOGE("ble", "host did not sync"); return HB_ERR; }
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
