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
#include "../src/core/hb_log.h"
#include "../src/core/hb_region.h"

#define MAX_AP 24
static bool s_init;
static hb_wifi_ap_t s_aps[MAX_AP];
static size_t s_naps;
/* N2: how many access points the last scan found, before the table's cap - the number hb_hal_wifi_found() answers. */
static size_t s_found;
static SemaphoreHandle_t s_lock;
static SemaphoreHandle_t s_done;
static volatile bool s_scan_done;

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

/* Bring the driver up without doing anything with it. The management AP is the
 * other caller: it used to be the first Wi-Fi action after power-on and failed
 * with ESP_ERR_WIFI_NOT_INIT, because the only esp_wifi_init in the tree lived in
 * this file's scan path (Q16). */
hb_result_t hb_hal_wifi_ready(void) { return ensure_init(); }

hb_result_t hb_hal_wifi_mac(bool ap, uint8_t out[6])
{
    if (!out) return HB_ERR_ARG;
    return esp_wifi_get_mac(ap ? WIFI_IF_AP : WIFI_IF_STA, out) == ESP_OK ? HB_OK : HB_ERR;
}

/* Q157: the only netif this file created was the station one. Nothing called
 * esp_netif_create_default_wifi_ap() and nothing called esp_netif_dhcps, so a client could
 * associate with the management AP and never receive an address: the whole web surface was
 * unreachable from the device it manages. The default AP netif brings its own DHCP server
 * with it (IDF starts dhcps for it), which is why there is no separate dhcps call here.
 * Created lazily, at the moment the AP is configured, so a device that never starts its AP
 * carries no AP interface. */
static bool ensure_ap_netif(void)
{
    static bool s_ap_netif;
    if (s_ap_netif) return true;
    if (!esp_netif_create_default_wifi_ap()) return false;
    s_ap_netif = true;
    return true;
}

hb_result_t hb_hal_wifi_ap_config(const char *ssid, const char *pass, uint8_t channel,
                                  uint8_t max_conn)
{
    if (!ssid || !ssid[0]) return HB_ERR_ARG;
    /* Q156 closed: an empty password used to select WIFI_AUTH_OPEN here. An access point that
     * serves the evidence surface is never open; without a password there is no AP. */
    if (!pass || strlen(pass) < 8) return HB_ERR_ARG;
    if (!ensure_ap_netif()) return HB_ERR;
    wifi_config_t c;
    memset(&c, 0, sizeof c);
    snprintf((char *)c.ap.ssid, sizeof c.ap.ssid, "%s", ssid);
    snprintf((char *)c.ap.password, sizeof c.ap.password, "%s", pass);
    c.ap.ssid_len = (uint8_t)strlen(ssid);
    c.ap.authmode = WIFI_AUTH_WPA2_PSK;
    c.ap.max_connection = max_conn;
    c.ap.channel = channel;
    return esp_wifi_set_config(WIFI_IF_AP, &c) == ESP_OK ? HB_OK : HB_ERR;
}

hb_result_t hb_hal_wifi_sta_config(const char *ssid, const char *pass, const uint8_t bssid[6])
{
    if (!ssid || !ssid[0]) return HB_ERR_ARG;
    wifi_config_t c;
    memset(&c, 0, sizeof c);
    snprintf((char *)c.sta.ssid, sizeof c.sta.ssid, "%s", ssid);
    if (pass) snprintf((char *)c.sta.password, sizeof c.sta.password, "%s", pass);
    /* Q422 closed: the driver joins the BSSID it is given. Without this the SSID is the only thing the station is told, and
     * the AP that answers may be any AP carrying that name. */
    if (bssid) {
        memcpy(c.sta.bssid, bssid, 6);
        c.sta.bssid_set = 1;
    }
    return esp_wifi_set_config(WIFI_IF_STA, &c) == ESP_OK ? HB_OK : HB_ERR;
}

hb_cap_t hb_hal_wifi_state(void)
{
    if (hb_hal_radio_mode() != HB_RADIO_IDLE) return HB_CAP_BUSY;
    return HB_CAP_READY;
}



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
    /* A scan that timed out was stopped, and IDF delivers SCAN_DONE for the stop too: that give lands in s_done
     * after the timeout path returned, and the next call's take then returns at once and reads the previous
     * scan's table as if it were this one - the page draws the old count with a fresh age. So the token is
     * drained before a scan starts, and again on the way out of a timeout, so a late give from the previous
     * scan cannot be mistaken for this one's. */
    while (xSemaphoreTake(s_done, 0) == pdTRUE) { }
    s_scan_done = false;
    /* Passive, and this is a product claim rather than a preference. D54 records
     * that the Wi-Fi HAL is receive-only and the README says the same, and an
     * active scan sends probe requests on every channel: a transmission the tree
     * says it does not make. The scan is slower and a hidden network appears with
     * an empty SSID instead of its name, which is the honest cost of the claim.
     * An active scan is a radio transmission and belongs behind a token as
     * HB_EFFECT_RADIO_TX if it is ever wanted; it is not a default. */
    wifi_scan_config_t sc = { .show_hidden = false, .scan_type = WIFI_SCAN_TYPE_PASSIVE };
    sc.scan_time.passive = 120;   // ms per channel: long enough to hear a beacon
    esp_err_t e = esp_wifi_scan_start(&sc, false);   // non-blocking: the watchdog stays fed
    if (e != ESP_OK) { HB_LOGE("wifi", "scan start failed: %s", esp_err_to_name(e)); return HB_ERR; }

    if (xSemaphoreTake(s_done, pdMS_TO_TICKS(timeout_ms ? timeout_ms : 12000)) != pdTRUE) {
        HB_LOGW("wifi", "scan timed out");
        esp_wifi_scan_stop();
        /* Drain what the stop is about to give, so the next call does not take this scan's completion. */
        while (xSemaphoreTake(s_done, 0) == pdTRUE) { }
        return HB_ERR_BUSY;
    }

    uint16_t n = 0;
    if (esp_wifi_scan_get_ap_num(&n) != ESP_OK || n == 0) {
        if (xSemaphoreTake(s_lock, pdMS_TO_TICKS(50)) == pdTRUE) { s_naps = 0; s_found = 0; xSemaphoreGive(s_lock); }
        return HB_OK;
    }
    /* N2: the count the scan found, before the table's cap. hb_hal_wifi_found() answered with s_naps, which is how
     * many rows the table holds - so a scan of 30 in a city reported 24 found, and the page that says "24 shown of 30"
     * could never say it on a device. The header has always promised the pre-cap number; this is the line that makes
     * it true. */
    const size_t found = n;
    if (n > MAX_AP) n = MAX_AP;
    wifi_ap_record_t *recs = calloc(n, sizeof(wifi_ap_record_t));
    if (!recs) return HB_ERR_NOMEM;
    uint16_t got = n;
    if (esp_wifi_scan_get_ap_records(&got, recs) != ESP_OK) {
        /* A22: a read that failed leaves nothing to show. The cache is cleared before the code goes back, because the
         * caller that ignores the code is exactly the one that would draw the previous scan - the numbers would be
         * right and the list would be a lie, and the page would say the radio saw something it did not. */
        free(recs);
        if (xSemaphoreTake(s_lock, pdMS_TO_TICKS(50)) == pdTRUE) { s_naps = 0; s_found = 0; xSemaphoreGive(s_lock); }
        if (count) *count = 0;
        return HB_ERR;
    }

    if (xSemaphoreTake(s_lock, pdMS_TO_TICKS(100)) == pdTRUE) {
        for (uint16_t i = 0; i < got; i++) {
            snprintf(s_aps[i].ssid, sizeof(s_aps[i].ssid), "%s",
                     recs[i].ssid[0] ? (const char *)recs[i].ssid : "<hidden>");
            s_aps[i].rssi = recs[i].rssi;
            s_aps[i].channel = recs[i].primary;
            s_aps[i].auth = (uint8_t)recs[i].authmode;
            memcpy(s_aps[i].bssid, recs[i].bssid, 6);
        }
        s_naps = got;
        s_found = found;
        xSemaphoreGive(s_lock);
    }
    free(recs);
    if (count) *count = got;
    HB_LOGI("wifi", "scan complete: %u access points", (unsigned)got);
    return HB_OK;
}

bool hb_hal_simulated(void) { return false; }
bool hb_hal_strip_tag_hidden(void) { return false; }
size_t hb_hal_wifi_found(void)
{
    lock_init();
    size_t n = 0;
    if (xSemaphoreTake(s_lock, pdMS_TO_TICKS(50)) == pdTRUE) { n = s_found; xSemaphoreGive(s_lock); }
    return n;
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

static void (*s_prom_cb)(const uint8_t *frame, int len, int8_t rssi, uint8_t channel);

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
    /* sig_len counts the 4-byte FCS, which is not an element: handed to the parser it invents a trailing SSID or RSN
     * element out of a checksum. The channel is the frame's own, not whatever the sweep has moved to since. */
    const int len = p->rx_ctrl.sig_len >= 4 ? (int)p->rx_ctrl.sig_len - 4 : 0;
    s_prom_cb(p->payload, len, (int8_t)p->rx_ctrl.rssi, (uint8_t)p->rx_ctrl.channel);
    s_in_cb = false;
    (void)type;
}

void hb_hal_wifi_capture_stats(uint32_t *frames, uint32_t *drops)
{
    if (frames) *frames = s_cap_frames;
    if (drops) *drops = s_cap_drops;
}

static void (*s_csi_cb)(const int8_t *buf, uint16_t len, int8_t rssi);
static volatile uint32_t s_csi_count;

static void csi_rx(void *ctx, wifi_csi_info_t *d)
{
    (void)ctx;
    if (!s_csi_cb || !d || !d->buf || !d->len) return;
    s_csi_count++;
    s_csi_cb(d->buf, d->len, (int8_t)d->rx_ctrl.rssi);
}

/* Q407: the promiscuous bit is held by a lease, and this file is the only holder of
 * it. The owner string is the label the arbiter logs and the page prints; it grants
 * nothing. A caller that asks for capture off with a name this file never granted is
 * refused here, before the driver bit is touched. */
#define HB_CAP_HOLDERS 2
typedef struct {
    char who[HB_ID_LEN];
    hb_lease_t lease;
    bool live;
} cap_hold_t;
static cap_hold_t s_cap_hold[HB_CAP_HOLDERS];

static cap_hold_t *cap_hold_find(const char *who)
{
    if (!who) return NULL;
    for (int i = 0; i < HB_CAP_HOLDERS; i++) {
        if (!s_cap_hold[i].live) continue;
        /* A hold whose lease the arbiter no longer recognises (a kill bumped
         * the generation) is stale: it must not resurrect after a rearm and
         * share the promiscuous bit with the new holder. */
        if (!hb_hal_capture_lease_live(&s_cap_hold[i].lease)) {
            s_cap_hold[i].live = false;
            s_cap_hold[i].who[0] = 0;
            continue;
        }
        if (strcmp(s_cap_hold[i].who, who) == 0) return &s_cap_hold[i];
    }
    return NULL;
}

static hb_result_t cap_take(const char *owner)
{
    if (cap_hold_find(owner)) return HB_OK;
    for (int i = 0; i < HB_CAP_HOLDERS; i++) {
        if (s_cap_hold[i].live) continue;
        const hb_result_t r = hb_hal_capture_acquire(owner, &s_cap_hold[i].lease);
        if (r != HB_OK) return r;
        snprintf(s_cap_hold[i].who, sizeof s_cap_hold[i].who, "%s", owner);
        s_cap_hold[i].live = true;
        return HB_OK;
    }
    return HB_ERR_BUSY;
}

static hb_result_t cap_drop(const char *owner)
{
    cap_hold_t *h = cap_hold_find(owner);
    if (!h) return HB_ERR_BUSY;   /* never granted here: the driver bit is not touched */
    const hb_result_t r = hb_hal_capture_release(&h->lease);
    if (r == HB_OK) { h->live = false; h->who[0] = 0; }
    return r;
}

hb_result_t hb_hal_wifi_csi(const char *owner, bool on,
                            void (*cb)(const int8_t *buf, uint16_t len, int8_t rssi))
{
    if (!on) {
        /* Release first: a caller that is not the holder must not be able to stop
         * the capture for the owner and then be refused the release, which would
         * leave the bookkeeping saying "held" while the driver had stopped. The
         * driver bit is cleared only when the release actually succeeded. */
        const hb_result_t rel = cap_drop(owner);
        if (rel != HB_OK) return rel;
        esp_wifi_set_csi(false);
        esp_wifi_set_promiscuous(false);
        s_csi_cb = NULL;
        return HB_OK;
    }
    if (ensure_init() != HB_OK) return HB_ERR_NO_HW;
    /* One promiscuous bit, one owner: a second feature is refused here instead of
     * having its capture turned off under it later (Q86). */
    const hb_result_t own = cap_take(owner);
    if (own != HB_OK) return own;

    wifi_csi_config_t cfg;
    memset(&cfg, 0, sizeof cfg);
    cfg.lltf_en = true;
    cfg.htltf_en = true;
    cfg.ltf_merge_en = true;
    cfg.channel_filter_en = false;
    cfg.manu_scale = false;
    s_csi_cb = cb;
    s_csi_count = 0;
    /* Configure first, enable the promiscuous bit last. The other order left
     * capture running with no CSI configured and no owner whenever a later call
     * failed, and the app then released the radio, so the arbiter said idle while
     * the driver copied every frame on the channel into a callback (Q85). */
    if (esp_wifi_set_csi_rx_cb(csi_rx, NULL) != ESP_OK) goto fail;
    if (esp_wifi_set_csi_config(&cfg) != ESP_OK) goto fail;
    if (esp_wifi_set_csi(true) != ESP_OK) goto fail;
    if (esp_wifi_set_promiscuous(true) != ESP_OK) goto fail;
    HB_LOGI("wifi", "csi on, receive only, owner %s", owner);
    return HB_OK;

fail:
    esp_wifi_set_csi(false);
    esp_wifi_set_promiscuous(false);
    esp_wifi_set_csi_rx_cb(NULL, NULL);
    s_csi_cb = NULL;
    (void)cap_drop(owner);
    HB_LOGE("wifi", "csi could not start; capture left off");
    return HB_ERR;
}

uint32_t hb_hal_wifi_csi_count(void) { return s_csi_count; }

static volatile uint8_t s_channel;

hb_result_t hb_hal_wifi_set_channel(const char *owner, uint8_t channel)
{
    if (!owner || !owner[0] || channel < 1) return HB_ERR_ARG;
    /* Region compliance by design: an unknown domain fails closed to the restrictive channel set until a domain is
     * positively configured, so a sweep cannot spend dwells where this design is not allowed to sit. */
    if (!hb_region_channel_allowed(hb_region_current(), channel)) return HB_ERR_PERM;
    if (hb_hal_radio_killed()) return HB_ERR_BUSY;
    if (!cap_hold_find(owner)) return HB_ERR_BUSY;   /* not the capture holder */
    if (ensure_init() != HB_OK) return HB_ERR_NO_HW;
    if (esp_wifi_set_channel(channel, WIFI_SECOND_CHAN_NONE) != ESP_OK) return HB_ERR;
    s_channel = channel;
    return HB_OK;
}

uint8_t hb_hal_wifi_channel(void) { return s_channel; }

hb_result_t hb_hal_wifi_promiscuous(const char *owner, bool on,
                                   void (*cb)(const uint8_t *frame, int len, int8_t rssi, uint8_t channel))
{
    if (!on) {
        const hb_result_t rel = cap_drop(owner);
        if (rel != HB_OK) return rel;
        esp_wifi_set_promiscuous(false);
        s_prom_cb = NULL;
        s_channel = 0;
        return HB_OK;
    }
    if (ensure_init() != HB_OK) return HB_ERR_NO_HW;
    const hb_result_t own = cap_take(owner);
    if (own != HB_OK) return own;
    s_prom_cb = cb;
    s_cap_frames = s_cap_drops = 0;
    s_in_cb = false;
    if (esp_wifi_set_promiscuous_rx_cb(prom_cb) != ESP_OK) goto fail;
    if (esp_wifi_set_promiscuous(true) != ESP_OK) goto fail;
    HB_LOGI("wifi", "passive monitor on (receive only), owner %s", owner);
    return HB_OK;

fail:
    esp_wifi_set_promiscuous(false);
    esp_wifi_set_promiscuous_rx_cb(NULL);
    s_prom_cb = NULL;
    (void)cap_drop(owner);
    HB_LOGE("wifi", "monitor could not start; capture left off");
    return HB_ERR;
}
