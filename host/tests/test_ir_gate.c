// deps: ../../components/qareen/interfaces/hb_hal_ir.c ../../components/qareen/src/core/hb_ir.c ../../components/qareen/src/core/hb_effect.c ../../components/qareen/interfaces/hb_radio.c ../../components/qareen/src/core/hb_log.c ../tests/stub_hal.c
// The order of the two side effects on the IR transmit path: the gate is asked
// before the radio is taken.
//
// The review found the branch taking the lease first, so a refused transmit came
// back as "the radio is busy", the gate was never consulted, and a monitor that
// was lawfully listening lost the arbiter to a call that could not transmit. The
// gate here is a stub that always refuses, which is the truth for C15 in every
// build, so what this suite measures is the order and the cost of a refusal, not
// the policy that refuses.
#include "hb_gate.h"
#include "hb_hal.h"
#include "hb_ir.h"
#include <stdio.h>
#include <string.h>

static int s_gate_asked;

/* The rule the real gate applies: a passive receive is allowed, an IR transmit is
 * refused because C15 is a stub. The arbiter asks this on every acquire, so the
 * stub has to answer both classes or the monitor cannot take the radio at all. */
hb_gate_decision_t hb_gate_check(hb_effect_t e, hb_authority_t authority)
{
    (void)authority;
    if (e == HB_EFFECT_IR_TX) { s_gate_asked++; return HB_GATE_REFUSED_PERM; }
    return HB_GATE_ALLOW;
}
hb_gate_decision_t hb_gate_check_target(hb_effect_t e, uint32_t target_ip_be, hb_authority_t authority)
{
    (void)target_ip_be; (void)authority;
    if (e == HB_EFFECT_IR_TX) { s_gate_asked++; return HB_GATE_REFUSED_PERM; }
    return HB_GATE_ALLOW;
}

static int s_fail, s_pass;
#define CHECK(cond, name) do { \
    if (cond) { s_pass++; } \
    else { s_fail++; printf("FAIL %s (line %d)\n", name, __LINE__); } \
} while (0)

int main(void)
{
    const hb_ir_target_t target = { .addr = 0x1234, .cmd = 0x56, .repeats = 1 };

    /* A monitor holds the radio, lawfully listening. A transmit the gate refuses
     * must not touch that lease, and must report the gate's answer. */
    hb_lease_t held;
    CHECK(hb_hal_radio_acquire("defense", HB_RADIO_MONITOR, HB_EFFECT_RADIO_RX, 0, &held) == HB_OK,
          "the monitor takes the radio");
    s_gate_asked = 0;
    const hb_result_t refused = hb_hal_ir_send_nec_target(&target);
    CHECK(s_gate_asked == 1, "the gate was asked while another app holds the radio");
    CHECK(refused == HB_ERR_PERM, "the refusal is the gate's, not the arbiter's");
    CHECK(strcmp(hb_hal_radio_owner(), "defense") == 0, "the monitor still holds the radio");

    /* With the radio free, a refused transmit leaves nothing held behind it. */
    CHECK(hb_hal_radio_release(&held) == HB_OK, "the monitor gives it back");
    s_gate_asked = 0;
    CHECK(hb_hal_ir_send_nec_target(&target) == HB_ERR_PERM, "refused with the radio free too");
    CHECK(s_gate_asked == 1, "the gate was asked once");
    CHECK(hb_hal_radio_owner()[0] == '\0', "no lease left behind by a refused transmit");
    CHECK(hb_hal_radio_acquire("csi", HB_RADIO_MONITOR, HB_EFFECT_RADIO_RX, 0, &held) == HB_OK,
          "the radio is free for the next owner");
    hb_hal_radio_release(&held);

    printf("%d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
