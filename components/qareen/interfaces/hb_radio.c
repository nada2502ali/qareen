#include "hb_hal.h"
#include "esp_wifi.h"
#include "hb_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include <stdio.h>
#include <string.h>

// One arbiter for everything that needs the radio stack. It used to live inside
// the Wi-Fi driver, which was the wrong place: a sub-GHz read, an NFC poll and a
// 2.4 GHz scan can collide on a real board, and the arbitration is not a Wi-Fi
// concern.
//
// The rules are deliberately strict: one owner at a time, the same mode while
// held, and a nested acquire by the same owner is counted so a matching release
// cannot free a radio that is still in use. Every refusal is counted and logged
// with both owners, because "not found" on a screen with no explanation is how a
// shared-bus bug looks to a person.

static SemaphoreHandle_t s_lock;
static char s_owner[HB_ID_LEN];
static hb_radio_mode_t s_mode = HB_RADIO_IDLE;
static uint8_t s_depth;
static uint32_t s_refusals;

static void lock_init(void)
{
    if (!s_lock) s_lock = xSemaphoreCreateMutex();
}

hb_result_t hb_hal_radio_acquire(const char *owner, hb_radio_mode_t mode)
{
    if (!owner) return HB_ERR_ARG;
    lock_init();
    if (xSemaphoreTake(s_lock, pdMS_TO_TICKS(50)) != pdTRUE) return HB_ERR_BUSY;

    hb_result_t r = HB_OK;
    if (s_mode != HB_RADIO_IDLE) {
        if (strcmp(s_owner, owner) != 0) {
            s_refusals++;
            HB_LOGW("radio", "%s wants mode %d, held by %s in mode %d", owner, (int)mode, s_owner, (int)s_mode);
            r = HB_ERR_BUSY;
        } else if (s_mode != mode) {
            s_refusals++;
            HB_LOGW("radio", "%s asked for mode %d while holding %d", owner, (int)mode, (int)s_mode);
            r = HB_ERR_BUSY;
        } else if (s_depth < 255) {
            s_depth++;
        }
    } else {
        s_mode = mode;
        s_depth = 1;
        snprintf(s_owner, sizeof(s_owner), "%s", owner);
    }
    xSemaphoreGive(s_lock);
    return r;
}

void hb_hal_radio_release(const char *owner)
{
    if (!owner) return;
    lock_init();
    if (xSemaphoreTake(s_lock, pdMS_TO_TICKS(50)) != pdTRUE) return;
    if (strcmp(s_owner, owner) == 0) {
        if (s_depth > 1) s_depth--;
        else { s_mode = HB_RADIO_IDLE; s_owner[0] = 0; s_depth = 0; }
    }
    xSemaphoreGive(s_lock);
}

hb_radio_mode_t hb_hal_radio_mode(void) { return s_mode; }
const char *hb_hal_radio_owner(void) { return s_owner; }
uint32_t hb_hal_radio_refusals(void) { return s_refusals; }

/* The Wi-Fi driver's mode, start and stop belong to the arbiter, not to whoever
 * wants the radio. hb_netmgr used to call esp_wifi_set_mode/start/stop directly,
 * so joining a network from the console or the Wi-Fi page changed the mode under
 * a defense capture that still believed it owned the radio, and later scans were
 * told "radio busy: defense" by an arbiter that had never heard of the join (N2).
 * These three require that `owner` holds the radio; the mode change takes
 * ownership when the radio is free and refuses when it is not. */
static bool owner_holds(const char *owner)
{
    if (!owner) return false;
    lock_init();
    if (xSemaphoreTake(s_lock, pdMS_TO_TICKS(50)) != pdTRUE) return false;
    const bool ok = s_mode != HB_RADIO_IDLE && strcmp(s_owner, owner) == 0;
    xSemaphoreGive(s_lock);
    return ok;
}

hb_result_t hb_hal_radio_wifi_mode(const char *owner, int wifi_mode)
{
    if (!owner) return HB_ERR_ARG;
    const hb_result_t a = hb_hal_radio_acquire(owner, HB_RADIO_WIFI);
    if (a != HB_OK) return a;
    if (esp_wifi_set_mode((wifi_mode_t)wifi_mode) != ESP_OK) {
        hb_hal_radio_release(owner);
        return HB_ERR;
    }
    return HB_OK;
}

hb_result_t hb_hal_radio_wifi_start(const char *owner)
{
    if (!owner_holds(owner)) {
        s_refusals++;
        HB_LOGW("radio", "%s asked to start wifi without the radio", owner ? owner : "?");
        return HB_ERR_BUSY;
    }
    /* Already started is not a failure: the HAL brings the driver up at boot. */
    const esp_err_t st = esp_wifi_start();
    return (st == ESP_OK || st == ESP_ERR_WIFI_STATE) ? HB_OK : HB_ERR;
}

hb_result_t hb_hal_radio_wifi_stop(const char *owner)
{
    if (!owner_holds(owner)) return HB_ERR_BUSY;
    esp_wifi_stop();
    hb_hal_radio_release(owner);
    return HB_OK;
}
