// Desktop backend used only by the UI render harness and the host unit tests.
// It is compiled out of the device firmware entirely.
#ifdef HB_HOST_BUILD
#include "hb_hal.h"
#include <string.h>
#include <stdio.h>

static hb_board_t s_b;
static hb_module_t s_m[4];

void hb_hal_init(void) {}
const hb_board_t *hb_hal_board(void)
{
    snprintf(s_b.name, sizeof(s_b.name), "ESP32-S3 (host render)");
    snprintf(s_b.profile, sizeof(s_b.profile), "field-kit");
    snprintf(s_b.device_id, sizeof(s_b.device_id), "QR-0A1B2C");
    s_b.known = true;
    return &s_b;
}
bool hb_hal_is_host(void) { return true; }
size_t hb_hal_modules(hb_module_t *out, size_t max)
{
    if (!s_m[0].present) {
        snprintf(s_m[0].id, HB_ID_LEN, "nfc");  snprintf(s_m[0].label, sizeof(s_m[0].label), "PN532 NFC");
        snprintf(s_m[1].id, HB_ID_LEN, "rf");   snprintf(s_m[1].label, sizeof(s_m[1].label), "CC1101 Sub-GHz");
        snprintf(s_m[2].id, HB_ID_LEN, "env2"); snprintf(s_m[2].label, sizeof(s_m[2].label), "SHT3x");
        for (int i = 0; i < 3; i++) s_m[i].present = true;
    }
    size_t n = 3 < max ? 3 : max;
    if (out) memcpy(out, s_m, n * sizeof(hb_module_t));
    return n;
}
hb_result_t hb_hal_rescan(void) { return HB_OK; }
hb_cap_t hb_hal_wifi_state(void) { return HB_CAP_READY; }
hb_result_t hb_hal_radio_acquire(const char *o, hb_radio_mode_t m) { (void)o; (void)m; return HB_OK; }
uint32_t hb_hal_radio_refusals(void) { return 0; }
void hb_hal_radio_release(const char *o) { (void)o; }
hb_radio_mode_t hb_hal_radio_mode(void) { return HB_RADIO_IDLE; }
const char *hb_hal_radio_owner(void) { return ""; }
hb_result_t hb_hal_wifi_scan(uint32_t t, size_t *c) { (void)t; if (c) *c = 0; return HB_OK; }
size_t hb_hal_wifi_results(hb_wifi_ap_t *o, size_t m) { (void)o; (void)m; return 0; }
bool hb_hal_ble_present(void) { return true; }
hb_result_t hb_hal_ble_scan(uint32_t t, size_t *c) { (void)t; if (c) *c = 0; return HB_OK; }
size_t hb_hal_ble_results(hb_ble_dev_t *o, size_t m) { (void)o; (void)m; return 0; }
hb_result_t hb_hal_gpio_config(int p, bool o) { (void)p; (void)o; return HB_OK; }
hb_result_t hb_hal_gpio_write(int p, int l) { (void)p; (void)l; return HB_OK; }
hb_result_t hb_hal_gpio_read(int p, int *l) { (void)p; if (l) *l = 0; return HB_OK; }
hb_result_t hb_hal_wifi_promiscuous(bool on, void (*cb)(const uint8_t *, int, int8_t)) { (void)on; (void)cb; return HB_OK; }
bool hb_hal_ir_present(void) { return false; }
hb_result_t hb_hal_ir_send_nec(uint16_t a, uint8_t c) { (void)a; (void)c; return HB_ERR_NO_HW; }
bool hb_hal_nfc_present(void) { return true; }
hb_result_t hb_hal_nfc_poll(char *u, size_t n) { if (u && n) u[0] = 0; return HB_ERR_NO_HW; }
bool hb_hal_subghz_present(void) { return true; }
hb_result_t hb_hal_subghz_status(char *o, size_t n) { snprintf(o, n, "CC1101 ready, RX only"); return HB_OK; }
size_t hb_hal_sensor_count(void) { return 2; }
hb_result_t hb_hal_sensor_read(size_t i, char *l, size_t ln, float *v, char *u, size_t un)
{
    if (i == 0) { snprintf(l, ln, "Temperature"); snprintf(u, un, "C"); *v = 31.4f; return HB_OK; }
    if (i == 1) { snprintf(l, ln, "Humidity"); snprintf(u, un, "%%"); *v = 46.0f; return HB_OK; }
    return HB_ERR_ARG;
}
hb_result_t hb_hal_storage_mount(void) { return HB_OK; }
bool hb_hal_storage_mounted(void) { return true; }
hb_result_t hb_hal_storage_usage(uint32_t *u, uint32_t *t) { if (u) *u = 1300000; if (t) *t = 3900000; return HB_OK; }
const char *hb_hal_storage_root(void) { return "/storage"; }
hb_result_t hb_hal_power_battery(int *p, bool *c) { if (p) *p = 78; if (c) *c = false; return HB_OK; }
hb_result_t hb_hal_power_temp(float *c) { if (c) *c = 41.5f; return HB_OK; }
#else
int hb_hal_host_unused(void) { return 0; }
#endif
