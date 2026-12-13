/* Item 9b's fixture: the access point's HAL. hb_netmgr.c is the module that decides two things and used to return one
 * code, and nothing on the host could reach it because its HAL lives behind ESP-IDF. This is that HAL as a harness:
 * every call answers, and the two answers the suite needs to vary - whether the driver is up, and whether the radio
 * will take the mode - are settable. A stub that answers without being settable is a test of the stub. */
#include "hb_hal.h"
#include <string.h>

static hb_result_t s_ready = HB_OK;
static hb_result_t s_mode = HB_OK;
static const char *s_owner = "none";

void stub_net_hal_wifi_ready(hb_result_t r) { s_ready = r; }
void stub_net_hal_wifi_mode(hb_result_t r) { s_mode = r; }

hb_result_t hb_hal_wifi_ready(void) { return s_ready; }

hb_result_t hb_hal_wifi_mac(bool ap, uint8_t out[6])
{
    (void)ap;
    static const uint8_t mac[6] = { 0x10, 0x20, 0x30, 0x40, 0x50, 0x60 };
    memcpy(out, mac, sizeof mac);
    return HB_OK;
}

hb_result_t hb_hal_wifi_ap_config(const char *ssid, const char *pass, uint8_t channel, uint8_t max_conn)
{
    (void)ssid; (void)pass; (void)channel; (void)max_conn;
    return HB_OK;
}

const char *hb_hal_radio_owner(void) { return s_owner; }

hb_result_t hb_hal_radio_wifi_mode(const char *owner, int wifi_mode)
{
    (void)wifi_mode;
    s_owner = owner;
    return s_mode;
}

hb_result_t hb_hal_radio_wifi_start(const char *owner) { s_owner = owner; return HB_OK; }
hb_result_t hb_hal_radio_wifi_stop(const char *owner) { (void)owner; s_owner = "none"; return HB_OK; }

hb_result_t hb_hal_wifi_sta_config(const char *ssid, const char *pass, const uint8_t *bssid)
{
    (void)ssid; (void)pass; (void)bssid;
    return HB_OK;
}

/* hb_effect.c's proof writer asks the gate for the target it is about; this suite is about the netmgr's two codes and
 * the access point given back, so the gate's answer is not the subject and says so. */
#include "hb_gate.h"
hb_gate_decision_t hb_gate_check_target(hb_effect_t e, uint32_t target_ip_be, hb_authority_t a)
{
    (void)e; (void)target_ip_be; (void)a;
    return HB_GATE_ALLOW;
}
