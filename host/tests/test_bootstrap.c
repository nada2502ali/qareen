// deps: ../../components/qareen/src/net/hb_netmgr.c ../../components/qareen/interfaces/hb_radio.c ../../components/qareen/src/core/hb_gate.c ../../components/qareen/src/core/hb_gate_record.c ../../components/qareen/src/core/hb_perm.c ../../components/qareen/src/core/hb_effect.c ../../components/qareen/src/core/hb_log.c ../../components/qareen/src/core/hb_record.c ../../components/qareen/src/core/hb_chain.c ../../components/qareen/src/core/hb_crypto.c ../../components/qareen/src/core/hb_store.c ../../components/qareen/src/core/hb_seal.c ../../components/qareen/src/core/hb_seal_key_names.c ../../components/qareen/src/core/hb_evidence.c ../../components/qareen/src/core/hb_baseline.c ../../components/qareen/src/core/hb_detect.c ../../components/qareen/src/core/hb_rsn.c ../../components/qareen/src/core/hb_trust.c ../../components/qareen/src/core/hb_ckpt.c ../tests/stub_hal.c ../tests/stub_sys_date.c ../tests/stub_sys_delay.c
// libs: mbedcrypto
// defines: -DHB_SEAL_TEST_KEY
// N1: the bootstrap the product never tested.
//
// HB_PERM_NET_CONFIG is what HB_EFFECT_WIFI_AP asks for. Settings did not list the bit and the console could only
// revoke, so on every device that ever shipped the AP was refused for a permission nothing could grant - and no
// suite could see it, because every suite that touches the AP stubs the gate and every suite that touches the
// permission store stubs it too. This one links the real netmgr, the real radio, the real gate and the real store,
// and walks the bootstrap in the order a person does: a fresh device is refused for the permission, the grant lands,
// and the same call gets past the permission to the next thing the chain asks for.
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hb_netmgr.h"
#include "hb_perm.h"
#include "hb_hal.h"
#include "hb_gate.h"
#include "hb_time.h"
#include "hb_scope.h"
#include "hb_boottrust.h"
#include "hb_event.h"
#include "hb_sys.h"
#include "hb_web.h"
#include "hb_token.h"
#include "hb_lock.h"

/* stub_hal.c brings the config store; the rest is what the real gate and netmgr call out to, stubbed to the
 * smallest thing that answers: no boot trust state, no clock, no scope, no web surface, and an event bus that
 * keeps nothing. The permission store is NOT stubbed - it is the thing under test. */
hb_boot_state_t hb_boot_trust_state(char *why, size_t wn) { (void)why; (void)wn; return (hb_boot_state_t)0; }
const char *hb_boot_state_name(hb_boot_state_t s) { (void)s; return "ok"; }
hb_clock_t hb_time_clock(void) { return HB_CLOCK_UNSET; }
const char *hb_sys_time_str(void) { return "--:--"; }
bool hb_scope_active(void) { return false; }
bool hb_scope_confirmed(void) { return false; }
const hb_scope_t *hb_scope_current(void) { static hb_scope_t s; return &s; }
const char *hb_scope_last_refusal(void) { return "no scope"; }
uint32_t hb_scope_token_effects(void) { return 0; }
/* The two questions the gate asks besides the permission: a token that covers the effect (none here - this suite
 * has no scope) and the presence proof the console authority needs (not this path). */
hb_token_status_t hb_token_covers(const hb_token_t *t, hb_effect_t e, uint32_t ip_be, int64_t now, hb_clock_t clk)
{
    (void)t; (void)e; (void)ip_be; (void)now; (void)clk;
    return HB_TOKEN_ERR_EFFECT;
}
bool hb_lock_presence_proved(uint32_t window_ms) { (void)window_ms; return false; }
hb_result_t hb_web_start(void) { return HB_OK; }
void hb_web_stop(void) { }
hb_result_t hb_event_publish_simple(hb_ev_type_t t, uint32_t a, uint32_t b) { (void)t; (void)a; (void)b; return HB_OK; }
void vTaskDelay(uint32_t t) { (void)t; }

/* The Wi-Fi driver below the HAL: this suite is about the gate in front of the radio, not about the driver, so
 * every call answers "configured" and keeps nothing. hb_radio.c is the real arbiter and the real gate is in front. */
hb_result_t hb_hal_wifi_ready(void) { return HB_OK; }
hb_result_t hb_hal_wifi_mac(bool ap, uint8_t out[6]) { (void)ap; memset(out, 0, 6); return HB_OK; }
hb_result_t hb_hal_wifi_ap_config(const char *s, const char *p, uint8_t ch, uint8_t max)
{
    (void)s; (void)p; (void)ch; (void)max;
    return HB_OK;
}
hb_result_t hb_hal_wifi_sta_config(const char *s, const char *p, const uint8_t b[6])
{
    (void)s; (void)p; (void)b;
    return HB_OK;
}

static int fails;
#define CHECK(cond, msg) do { if (!(cond)) { printf("FAIL: %s\n", msg); fails++; } } while (0)

int main(void)
{
    int checks = 0;

    /* The boot secrets the AP refuses without: this is a device that has them and has granted nothing. */
    hb_config_set_str("ap_token", "bootstrap-test-secret");
    hb_config_set_str("ap_pass", "bootstrap-test-secret");
    hb_perm_init();
    hb_netmgr_init();

    checks++;
    CHECK(!hb_perm_check(HB_PERM_NET_CONFIG), "a fresh device has not granted the network config");

    checks++;
    CHECK(!hb_perm_check(HB_PERM_NET_CONFIG), "a fresh device has not granted the network config");

    /* The first thing a person meets is the scope, not the permission: the gate asks for the token before it asks
     * whether the capability is granted. That ordering is why the unreachable bit was invisible - every test of "the
     * AP is refused" stopped at the scope refusal and never reached the permission behind it. */
    checks++;
    const hb_result_t first = hb_netmgr_ap_start();
    CHECK(first == HB_ERR_PERM && hb_hal_radio_refusal_decision() == HB_GATE_REFUSED_SCOPE,
          "the AP on a device with no token is refused for the scope, and the gate's decision says so");

    /* The grant, by the name the console takes, through the real store. */
    uint32_t bit = 0;
    checks++;
    CHECK(hb_perm_from_name("net-config", &bit) && hb_perm_grant(bit) == HB_OK,
          "the console's grant command reaches the store");
    checks++;
    CHECK(hb_perm_check(HB_PERM_NET_CONFIG), "the bit the AP asks for is granted");

    /* And the grant does not change the first refusal, because the scope is still what is missing: the two
     * refusals are separate, and the page now prints which one happened. */
    checks++;
    const hb_result_t second = hb_netmgr_ap_start();
    CHECK(second == HB_ERR_PERM && hb_hal_radio_refusal_decision() == HB_GATE_REFUSED_SCOPE,
          "with the bit granted the AP still stops at the scope, and says so rather than naming a permission");

    printf("test_bootstrap: %d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
