// deps: ../../components/qareen/interfaces/hb_radio.c ../../components/qareen/src/core/hb_log.c ../tests/stub_hal.c
// The arbiter's rules, on the host, because they are the rules that keep one
// feature from turning another feature's capture off (Q86) and that decide what a
// release by a stranger does (Q87). The device compiles the same file.
//
// Q407 changed the handle from a name to a lease. The rules did not change; what
// changed is that a caller can no longer become the owner by spelling the owner's
// name, so the cases below hold a lease and present it. The new behaviour - kill,
// rearm, forgery counting and the blind window ring - is test_arbiter.c, because a
// suite that grows past one subject stops being a suite.
//
// Not covered here: the mutex failing to be taken. There is no way to make a host
// semaphore time out, so Q87's retry-and-report path is proved by reading it and by
// the device build, and this suite says so rather than implying otherwise.
#include <stdio.h>
#include <string.h>
#include "hb_hal.h"
#include "hb_gate.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

// The host has no FreeRTOS, so the arbiter's mutex is a no-op here. That is also
// why the "lock busy" path cannot be provoked in this suite.
SemaphoreHandle_t xSemaphoreCreateMutex(void) { return (SemaphoreHandle_t)1; }
int xSemaphoreTake(SemaphoreHandle_t m, uint32_t t) { (void)m; (void)t; return pdTRUE; }
int xSemaphoreGive(SemaphoreHandle_t m) { (void)m; return pdTRUE; }

static int s_pass, s_fail;
static void check(const char *what, bool ok)
{
    if (ok) s_pass++;
    else { s_fail++; printf("  FAIL %s\n", what); }
}


/* Q437: acquisition now asks the gate. The gate's own verdicts are measured in test_gate; what this
 * suite measures is that acquisition asks it, says which effect and target it was given, and honours a
 * refusal by granting nothing. A stub that always allowed would let acquire ignore the answer. */
static int s_gate_calls;
static hb_gate_decision_t s_gate_verdict = HB_GATE_ALLOW;
static hb_effect_t s_gate_last_effect;
static uint32_t s_gate_last_target = 1u;
/* Q447: the authority is recorded too. hb_radio.c used to skip the gate for a receive and write the
 * record itself, so which class a receive is offered was decided in the interface file. */
static hb_authority_t s_gate_last_authority;
hb_gate_decision_t hb_gate_check_target(hb_effect_t e, uint32_t ip_be, hb_authority_t a)
{
    s_gate_calls++;
    s_gate_last_effect = e;
    s_gate_last_target = ip_be;
    s_gate_last_authority = a;
    return s_gate_verdict;
}

int main(void)
{
    hb_lease_t a = HB_LEASE_NONE, b = HB_LEASE_NONE;

    // ---- the radio itself
    check("a free radio is granted", hb_hal_radio_acquire("defense", HB_RADIO_MONITOR, HB_EFFECT_RADIO_RX, 0, &a) == HB_OK);
    check("the grant fills the lease", a.gen != 0 && a.tag != 0);
    check("the owner is named", strcmp(hb_hal_radio_owner(), "defense") == 0);
    const uint32_t r0 = hb_hal_radio_refusals();
    check("a second owner is refused", hb_hal_radio_acquire("csi", HB_RADIO_MONITOR, HB_EFFECT_RADIO_RX, 0, &b) == HB_ERR_BUSY);
    check("the refusal is counted", hb_hal_radio_refusals() == r0 + 1);
    check("the refusal did not steal the radio", strcmp(hb_hal_radio_owner(), "defense") == 0);
    check("a lease this arbiter never granted cannot release it", hb_hal_radio_release(&b) == HB_ERR_BUSY);
    check("the radio is still held", strcmp(hb_hal_radio_owner(), "defense") == 0);
    hb_lease_t a2 = HB_LEASE_NONE;
    check("a nested acquire is granted", hb_hal_radio_acquire("defense", HB_RADIO_MONITOR, HB_EFFECT_RADIO_RX, 0, &a2) == HB_OK);
    check("the first release keeps it", hb_hal_radio_release(&a) == HB_OK &&
                                        strcmp(hb_hal_radio_owner(), "defense") == 0);
    check("the second release frees it", hb_hal_radio_release(&a2) == HB_OK &&
                                         hb_hal_radio_owner()[0] == 0);
    check("a different mode from the same owner is refused",
          hb_hal_radio_acquire("defense", HB_RADIO_MONITOR, HB_EFFECT_RADIO_RX, 0, &a) == HB_OK &&
          hb_hal_radio_acquire("defense", HB_RADIO_SCAN, HB_EFFECT_RADIO_RX, 0, &b) == HB_ERR_BUSY);
    check("released again", hb_hal_radio_release(&a) == HB_OK);
    check("a NULL owner is an argument error", hb_hal_radio_acquire(NULL, HB_RADIO_MONITOR, HB_EFFECT_RADIO_RX, 0, &a) == HB_ERR_ARG);
    check("a NULL lease is an argument error", hb_hal_radio_release(NULL) == HB_ERR_ARG);
    check("a NULL out is an argument error", hb_hal_radio_acquire("defense", HB_RADIO_MONITOR, HB_EFFECT_RADIO_RX, 0, NULL) == HB_ERR_ARG);

    // ---- capture: the one promiscuous bit
    const uint32_t c0 = hb_hal_capture_refusals();
    hb_lease_t cap = HB_LEASE_NONE, cap2 = HB_LEASE_NONE;
    check("capture is granted to the first owner", hb_hal_capture_acquire("csi", &cap) == HB_OK);
    check("capture names its owner", strcmp(hb_hal_capture_owner(), "csi") == 0);
    check("a second feature is refused capture",
          hb_hal_capture_acquire("defense", &cap2) == HB_ERR_BUSY);
    check("the capture refusal is counted", hb_hal_capture_refusals() == c0 + 1);
    check("a lease this arbiter never granted cannot turn capture off",
          hb_hal_capture_release(&cap2) == HB_ERR_BUSY);
    check("capture is still on for its owner", strcmp(hb_hal_capture_owner(), "csi") == 0);
    check("the owner can turn capture off", hb_hal_capture_release(&cap) == HB_OK);
    check("capture is off", hb_hal_capture_owner()[0] == 0);
    check("the next feature can take it", hb_hal_capture_acquire("defense", &cap) == HB_OK);
    check("and gives it back", hb_hal_capture_release(&cap) == HB_OK);
    check("an empty owner is refused", hb_hal_capture_acquire("", &cap) == HB_ERR_ARG);

    /* A21: the one promiscuous bit can have two holders, and the count is what keeps one holder's release from turning
     * it off under the other. Not reachable today - no feature asks twice - and that is exactly why it needs a case:
     * the next feature that asks twice would otherwise free the bit from under whoever asked first. */
    {
        hb_lease_t a = HB_LEASE_NONE, b = HB_LEASE_NONE;
        check("a holder takes capture", hb_hal_capture_acquire("csi", &a) == HB_OK);
        check("the same owner asking again is granted, not refused", hb_hal_capture_acquire("csi", &b) == HB_OK);
        check("and it is the same bit, so the lease is the same lease", a.gen == b.gen && a.tag == b.tag);
        check("the first holder's release does not free it", hb_hal_capture_release(&a) == HB_OK);
        check("capture is still on for the second holder", strcmp(hb_hal_capture_owner(), "csi") == 0);
        check("and its lease is still live", hb_hal_capture_lease_live(&b));
        check("the second holder's release frees it", hb_hal_capture_release(&b) == HB_OK);
        check("capture is off", hb_hal_capture_owner()[0] == 0);
        check("and a third release is refused, because there is nothing to release",
              hb_hal_capture_release(&b) == HB_ERR_BUSY);
    }


    /* Q437: the radio is where an action on the world starts, so acquisition asks the gate. This suite
     * measures what acquire does with the answer, not what the answer should be - the gate's verdicts are
     * test_gate's - so the verdict is held at a refusal here and no row asserts that a call was allowed.
     * The stub records what it was told before it answers, so the effect and target acquire passes are
     * measured without depending on the decision. */
    s_gate_calls = 0;
    s_gate_verdict = HB_GATE_REFUSED_TOKEN;
    hb_lease_t g2 = HB_LEASE_NONE;
    check("Q437 a refusal grants no lease",
          hb_hal_radio_acquire("gate-probe", HB_RADIO_SCAN, HB_EFFECT_RADIO_TX, 0, &g2) == HB_ERR_PERM &&
              g2.gen == 0 && g2.slot == 0);
    check("Q437 the gate is asked once per acquire", s_gate_calls == 1);
    check("Q437 the gate is told which effect the caller named", s_gate_last_effect == HB_EFFECT_RADIO_TX);
    check("Q437 the gate is told the target the caller named", s_gate_last_target == 0);
    s_gate_verdict = HB_GATE_ALLOW;

    /* Q447: a passive acquisition asks the gate like every other effect. It used to write its own record
     * and carry on, so an app could take a radio on a device whose image the manifest disowns and no
     * decision existed to read afterwards. The verdict is held at a refusal for the second half, because
     * what this suite measures is that the answer is asked for and honoured, not what the answer is. */
    s_gate_calls = 0;
    s_gate_verdict = HB_GATE_ALLOW;
    hb_lease_t g3 = HB_LEASE_NONE;
    const hb_result_t rx = hb_hal_radio_acquire("rx-probe", HB_RADIO_SCAN, HB_EFFECT_RADIO_RX, 0, &g3);
    check("Q447 a passive acquire asks the gate", s_gate_calls == 1);
    check("Q447 it asks about the receive", s_gate_last_effect == HB_EFFECT_RADIO_RX);
    check("Q447 it asks as the passive class, not with a scope token",
          s_gate_last_authority == HB_AUTH_PASSIVE);
    check("Q447 it names no target", s_gate_last_target == 0);
    check("Q447 and it is not an argument error", rx != HB_ERR_ARG);
    if (rx == HB_OK) hb_hal_radio_release(&g3);

    s_gate_calls = 0;
    s_gate_verdict = HB_GATE_REFUSED_IMAGE;
    const uint32_t rx_before = hb_hal_radio_refusals();
    hb_lease_t g4 = HB_LEASE_NONE;
    check("Q447 a refusal on a passive acquire grants no lease",
          hb_hal_radio_acquire("rx-probe", HB_RADIO_SCAN, HB_EFFECT_RADIO_RX, 0, &g4) == HB_ERR_PERM &&
              g4.gen == 0 && g4.slot == 0);
    check("Q447 the refusal is counted", hb_hal_radio_refusals() == rx_before + 1);
    s_gate_verdict = HB_GATE_ALLOW;

    printf("%d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
