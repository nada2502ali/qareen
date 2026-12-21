// deps: ../../components/qareen/interfaces/hb_radio.c ../../components/qareen/src/core/hb_log.c ../tests/stub_hal.c
// A page-driven Wi-Fi join is a transmit, and the record has to say so.
//
// hb_hal_radio_wifi_mode asked the arbiter for HB_EFFECT_RADIO_RX with the passive
// authority whatever the mode was. A join in STA associates, which transmits, and an
// AP beacons - so the chain recorded "radio_receive / passive" for a thing that put
// frames on the air, while the same join typed at the console was gated as a console
// write. This suite measures the class the arbiter is asked to decide, and what a
// caller sees when the gate refuses.
#include "hb_hal.h"
#include "hb_gate.h"
#include <stdio.h>

static hb_gate_decision_t s_verdict = HB_GATE_ALLOW;
static int s_gate_calls;
static hb_effect_t s_last_effect;
static hb_authority_t s_last_authority;

hb_gate_decision_t hb_gate_check_target(hb_effect_t e, uint32_t ip_be, hb_authority_t a)
{
    (void)ip_be;
    s_gate_calls++;
    s_last_effect = e;
    s_last_authority = a;
    return s_verdict;
}

static int s_fail, s_pass;
#define CHECK(cond, name) do { \
    if (cond) { s_pass++; } \
    else { s_fail++; printf("FAIL %s (line %d)\n", name, __LINE__); } \
} while (0)

/* esp_wifi_types.h's WIFI_MODE_STA; the host build takes the number. */
#define MODE_STA 1

int main(void)
{
    hb_lease_t lease = HB_LEASE_NONE;

    s_verdict = HB_GATE_ALLOW;
    s_gate_calls = 0;
    CHECK(hb_hal_radio_wifi_mode("netmgr", HB_EFFECT_WIFI_JOIN, MODE_STA, &lease) == HB_OK,
          "an allowed join takes the radio");
    CHECK(s_gate_calls == 1, "the gate was asked once");
    /* This assertion used to read HB_EFFECT_RADIO_TX and that was the defect: RADIO_TX maps to C13, which
     * refuses unconditionally, so every join was refused by the register and the page blamed a busy radio.
     * A join is now its own act with its own row, and the assertion that said otherwise is the one that
     * had to change - it is the red direction for the fix. */
    CHECK(s_last_effect == HB_EFFECT_WIFI_JOIN, "the join is decided as a join, not as a radio transmit");
    CHECK(s_last_authority == HB_AUTH_SCOPE_TOKEN, "and it is offered the scoped authority, not the passive one");
    CHECK(hb_hal_radio_release(&lease) == HB_OK, "the lease goes back");

    s_verdict = HB_GATE_REFUSED_PERM;
    s_gate_calls = 0;
    lease = HB_LEASE_NONE;
    CHECK(hb_hal_radio_wifi_mode("netmgr", HB_EFFECT_WIFI_JOIN, MODE_STA, &lease) == HB_ERR_PERM,
          "a refused join comes back as the gate's refusal");
    CHECK(s_gate_calls == 1, "the gate was asked before any lease was handed out");
    CHECK(hb_hal_radio_owner()[0] == '\0', "and no lease was taken by the refused join");

    /* The access point is the other act that used to borrow RADIO_TX. It is decided as its own effect, so a
     * record can tell a device serving a network from a device joining one. */
    s_verdict = HB_GATE_ALLOW;
    s_gate_calls = 0;
    lease = HB_LEASE_NONE;
    CHECK(hb_hal_radio_wifi_mode("netmgr", HB_EFFECT_WIFI_AP, MODE_STA, &lease) == HB_OK,
          "an allowed access point takes the radio");
    CHECK(s_last_effect == HB_EFFECT_WIFI_AP, "and it is decided as an access point, not as a join");
    CHECK(hb_hal_radio_release(&lease) == HB_OK, "the access point's lease goes back");

    printf("%d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
