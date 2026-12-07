#include "hb_hal.h"

// REFUSED BY DESIGN. This file has no raw transmit path and must not grow one.
// esp_wifi_80211_tx is documented at IDF v5.5.6 for beacon, probe request,
// probe response, action and non-QoS data frames only; deauthentication and
// disassociation are not on that list. Projects that send them either have a
// driver that accepts more than documented or patch the stack, and that is an
// unproven bench test. Even if it passes, deauth stays refused under file 11.
// Nothing here, in the docs or on screen may claim we can transmit deauth.
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include "esp_wifi.h"
#include "esp_netif.h"
#include "esp_event.h"
#include "freertos/semphr.h"
#include "hb_log.h"

#define MAX_AP 24
static bool s_init;
static hb_wifi_ap_t s_aps[MAX_AP];
static size_t s_naps;
static SemaphoreHandle_t s_lock;
static SemaphoreHandle_t s_done;
static volatile bool s_scan_done;
static hb_radio_mode_t s_mode = HB_RADIO_IDLE;
static char s_owner[HB_ID_LEN];

static void lock_init(void)
{
    if (!s_lock) s_lock = xSemaphoreCreateMutex();
    if (!s_done) s_done = xSemaphoreCreateBinary();
}

static hb_result_t ensure_init(void)
{
    if (s_init) return HB_OK;
    esp_err_t e = esp_netif_init();
    if (e != ESP_OK && e != ESP_ERR_INVALID_STATE) return HB_ERR;
    e = esp_event_loop_create_default();
    if (e != ESP_OK && e != ESP_ERR_INVALID_STATE) return HB_ERR;
    if (!esp_netif_create_default_wifi_sta()) return HB_ERR;
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    if (esp_wifi_init(&cfg) != ESP_OK) return HB_ERR;
    if (esp_wifi_set_storage(WIFI_STORAGE_RAM) != ESP_OK) return HB_ERR;
    if (esp_wifi_set_mode(WIFI_MODE_STA) != ESP_OK) return HB_ERR;
    if (esp_wifi_start() != ESP_OK) return HB_ERR;
    s_init = true;
    HB_LOGI("wifi", "radio ready (station mode)");
    return HB_OK;
}

hb_cap_t hb_hal_wifi_state(void)
{
    if (s_mode != HB_RADIO_IDLE) return HB_CAP_BUSY;
    return HB_CAP_READY;
}

hb_result_t hb_hal_radio_acquire(const char *owner, hb_radio_mode_t mode)
{
    lock_init();
    if (!owner) return HB_ERR_ARG;
    if (xSemaphoreTake(s_lock, pdMS_TO_TICKS(50)) != pdTRUE) return HB_ERR_BUSY;
    hb_result_t r = HB_OK;
    if (s_mode != HB_RADIO_IDLE && strcmp(s_owner, owner) != 0) {
        r = HB_ERR_BUSY;
    } else {
        if (s_mode != mode && s_mode != HB_RADIO_IDLE) {
            // switching modes always drops the previous one first
            if (s_mode == HB_RADIO_MONITOR) esp_wifi_set_promiscuous(false);
        }
        s_mode = mode;
        snprintf(s_owner, sizeof(s_owner), "%s", owner);
        if (mode == HB_RADIO_MONITOR) {
            if (ensure_init() != HB_OK) { s_mode = HB_RADIO_IDLE; r = HB_ERR_NO_HW; }
        }
    }
    xSemaphoreGive(s_lock);
    return r;
}

void hb_hal_radio_release(const char *owner)
{
    lock_init();
    if (!owner || xSemaphoreTake(s_lock, pdMS_TO_TICKS(50)) != pdTRUE) return;
    if (strcmp(s_owner, owner) == 0) {
        if (s_mode == HB_RADIO_MONITOR) esp_wifi_set_promiscuous(false);
        s_mode = HB_RADIO_IDLE;
        s_owner[0] = 0;
    }
    xSemaphoreGive(s_lock);
}

hb_radio_mode_t hb_hal_radio_mode(void) { return s_mode; }
const char *hb_hal_radio_owner(void) { return s_owner; }

static void scan_event_handler(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg; (void)base; (void)data;
    if (id == WIFI_EVENT_SCAN_DONE) {
        s_scan_done = true;
        if (s_done) xSemaphoreGive(s_done);
    }
}

hb_result_t hb_hal_wifi_scan(uint32_t timeout_ms, size_t *count)
{
    if (count) *count = 0;
    lock_init();
    if (ensure_init() != HB_OK) return HB_ERR_NO_HW;

    static bool handler_added;
    if (!handler_added) {
        esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_SCAN_DONE, scan_event_handler, NULL);
        handler_added = true;
    }
    s_scan_done = false;
    wifi_scan_config_t sc = { .show_hidden = false, .scan_type = WIFI_SCAN_TYPE_ACTIVE };
    esp_err_t e = esp_wifi_scan_start(&sc, false);   // non-blocking: the watchdog stays fed
    if (e != ESP_OK) { HB_LOGE("wifi", "scan start failed: %s", esp_err_to_name(e)); return HB_ERR; }

    if (xSemaphoreTake(s_done, pdMS_TO_TICKS(timeout_ms ? timeout_ms : 12000)) != pdTRUE) {
        HB_LOGW("wifi", "scan timed out");
        esp_wifi_scan_stop();
        return HB_ERR_BUSY;
    }

    uint16_t n = 0;
    if (esp_wifi_scan_get_ap_num(&n) != ESP_OK || n == 0) {
        if (xSemaphoreTake(s_lock, pdMS_TO_TICKS(50)) == pdTRUE) { s_naps = 0; xSemaphoreGive(s_lock); }
        return HB_OK;
    }
    if (n > MAX_AP) n = MAX_AP;
    wifi_ap_record_t *recs = calloc(n, sizeof(wifi_ap_record_t));
    if (!recs) return HB_ERR_NOMEM;
    uint16_t got = n;
    if (esp_wifi_scan_get_ap_records(&got, recs) != ESP_OK) { free(recs); return HB_ERR; }

    if (xSemaphoreTake(s_lock, pdMS_TO_TICKS(100)) == pdTRUE) {
        for (uint16_t i = 0; i < got; i++) {
            snprintf(s_aps[i].ssid, sizeof(s_aps[i].ssid), "%s",
                     recs[i].ssid[0] ? (const char *)recs[i].ssid : "<hidden>");
            s_aps[i].rssi = recs[i].rssi;
            s_aps[i].channel = recs[i].primary;
            s_aps[i].auth = (uint8_t)recs[i].authmode;
        }
        s_naps = got;
        xSemaphoreGive(s_lock);
    }
    free(recs);
    if (count) *count = got;
    HB_LOGI("wifi", "scan complete: %u access points", (unsigned)got);
    return HB_OK;
}

size_t hb_hal_wifi_results(hb_wifi_ap_t *out, size_t max)
{
    lock_init();
    size_t n = 0;
    if (xSemaphoreTake(s_lock, pdMS_TO_TICKS(50)) == pdTRUE) {
        n = s_naps < max ? s_naps : max;
        if (out) memcpy(out, s_aps, n * sizeof(hb_wifi_ap_t));
        xSemaphoreGive(s_lock);
    }
    return n;
}

static void (*s_prom_cb)(const uint8_t *frame, int len, int8_t rssi);

static volatile bool s_in_cb;
static volatile uint32_t s_cap_frames, s_cap_drops;

static void prom_cb(void *buf, wifi_promiscuous_pkt_type_t type)
{
    if (!s_prom_cb || !buf) return;
    // One frame in flight, and nothing that allocates or waits. If the consumer
    // is still busy the frame is dropped and counted rather than queued: an
    // unbounded queue inside a receive callback is how a sniffer starves the
    // radio it is watching, and a silent drop is how a capture lies about what
    // it saw.
    if (s_in_cb) { s_cap_drops++; return; }
    s_in_cb = true;
    const wifi_promiscuous_pkt_t *p = (const wifi_promiscuous_pkt_t *)buf;
    s_cap_frames++;
    s_prom_cb(p->payload, (int)p->rx_ctrl.sig_len, (int8_t)p->rx_ctrl.rssi);
    s_in_cb = false;
    (void)type;
}

void hb_hal_wifi_capture_stats(uint32_t *frames, uint32_t *drops)
{
    if (frames) *frames = s_cap_frames;
    if (drops) *drops = s_cap_drops;
}

hb_result_t hb_hal_wifi_promiscuous(bool on, void (*cb)(const uint8_t *frame, int len, int8_t rssi))
{
    if (on && ensure_init() != HB_OK) return HB_ERR_NO_HW;
    s_prom_cb = cb;
    if (on) {
        s_cap_frames = s_cap_drops = 0;
        s_in_cb = false;
        if (esp_wifi_set_promiscuous_rx_cb(prom_cb) != ESP_OK) return HB_ERR;
        if (esp_wifi_set_promiscuous(true) != ESP_OK) return HB_ERR;
        HB_LOGI("wifi", "passive monitor on (receive only)");
    } else {
        esp_wifi_set_promiscuous(false);
        s_prom_cb = NULL;
        HB_LOGI("wifi", "passive monitor off");
    }
    return HB_OK;
}
