/* Item 9b's fixture: the access point's HAL. hb_netmgr.c is the module that decides two things and used to return one
 * code, and nothing on the host could reach it because its HAL lives behind ESP-IDF. This is that HAL as a harness:
 * every call answers, and the two answers the suite needs to vary - whether the driver is up, and whether the radio
 * will take the mode - are settable. A stub that answers without being settable is a test of the stub. */
#include "hb_hal.h"
#include <string.h>

static hb_result_t s_ready = HB_OK;
static hb_result_t s_mode = HB_OK;
static hb_result_t s_start = HB_OK;
static const char *s_owner = "none";

void stub_net_hal_wifi_ready(hb_result_t r) { s_ready = r; }
void stub_net_hal_wifi_mode(hb_result_t r) { s_mode = r; }
void stub_net_hal_wifi_start(hb_result_t r) { s_start = r; }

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

/* The audit of 18 Dec, items 1-2: the mode call hands the caller the lease it was granted, and the suite counts
 * what netmgr did with it - granted, given back, on which path. A stub that answered without a lease could not
 * tell a caller that gives the radio back from one that leaks it. */
static hb_lease_t s_lease;
static uint32_t s_gen = 1;
int s_leases_out;      /* grants made */
int s_leases_back;     /* grants given back through hb_hal_radio_release/give_back */
void stub_net_hal_reset_leases(void) { s_leases_out = 0; s_leases_back = 0; s_gen = 1; }

hb_result_t hb_hal_radio_wifi_mode(const char *owner, hb_effect_t effect, int wifi_mode, hb_lease_t *out)
{
    (void)wifi_mode;
    s_owner = owner;
    if (s_mode != HB_OK) return s_mode;
    if (!out) return HB_ERR_ARG;
    s_lease = (hb_lease_t){ s_gen++, 0, 0 };
    *out = s_lease;
    s_leases_out++;
    return HB_OK;
}

/* The driver calls take a lease now (D152). This harness has no arbiter, so it cannot check one: what the suite
 * measures is whether netmgr starts the access point and whether a failed start gives the radio back, so the stub
 * answers with the configured result and keeps the owner name it reports for the status line. */
hb_result_t hb_hal_radio_wifi_start(const hb_lease_t *lease) { (void)lease; s_owner = "netmgr"; return s_start; }
hb_result_t hb_hal_radio_wifi_stop(const hb_lease_t *lease) { (void)lease; s_owner = "none"; return HB_OK; }

/* The one release the arbiter would take, and it takes it once: a second copy of a lease is a forgery on the device,
 * and a stub that accepted it would let a double release read as two successful ones. */
hb_result_t hb_hal_radio_release(const hb_lease_t *lease)
{
    if (!lease || lease->gen != s_lease.gen) return HB_ERR_BUSY;
    s_lease.gen = 0;
    s_leases_back++;
    return HB_OK;
}

/* Every lease the owner holds, as the device's arbiter gives it back: the access point's stop is the holder's own
 * act and names no lease, so the stub spends the one it granted. */
uint32_t hb_hal_radio_release_owner(const char *owner)
{
    if (!owner || s_lease.gen == 0) return 0;
    s_lease.gen = 0;
    s_leases_back++;
    return 1;
}

/* The arbiter's one way back for a lease, as the device has it. The rule itself is test_arbiter's subject; here it
 * only has to behave like the device's, so netmgr's paths are measured against a release that can be refused. */
hb_result_t hb_hal_radio_give_back(hb_lease_t *lease, bool *held, const char *who)
{
    (void)who;
    if (!lease || !held) return HB_ERR_ARG;
    const hb_result_t r = hb_hal_radio_release(lease);
    *held = (r != HB_OK);
    return r;
}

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
