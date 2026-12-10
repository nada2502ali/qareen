// deps: ../../components/qareen/src/core/hb_gate.c ../../components/qareen/src/core/hb_gate_record.c ../../components/qareen/src/core/hb_scope.c ../../components/qareen/src/core/hb_token.c ../../components/qareen/src/core/hb_lock.c ../tests/stub_hal.c ../tests/stub_log.c
// libs: mbedcrypto
// Q586 closed: the gate re-derives presence instead of believing a label, and presence ends when it ends.
//
// This suite runs the REAL hb_gate_check_target() against the REAL lock. The scope, the token and the permission
// bits are stubs on purpose: the device under test is a device with no engagement, which is the state the defect
// was found in, and the seam under test is presence rather than the scope.
//
// What it cannot show: a real clock, a real PIN hash store, or the console's session timeout. The window is moved
// into the past by a named host seam in hb_lock.c rather than by waiting.
#include <stdio.h>
#include <string.h>
#include "hb_gate.h"
#include "hb_lock.h"
#include "hb_scope.h"
#include "hb_token.h"
#include "hb_boottrust.h"

static int fails, checks;
static void expect(const char *what, hb_gate_decision_t got, hb_gate_decision_t want)
{
    checks++;
    if (got != want) {
        printf("  FAIL %s: %s, wanted %s\n", what, hb_gate_decision_name(got), hb_gate_decision_name(want));
        fails++;
    }
}

/* Neighbours with their own suites: no engagement, no boot manifest, no capability bits, no record. */
hb_boot_state_t hb_boot_trust_state(char *why, size_t wn) { if (why && wn) why[0] = 0; return HB_BOOT_VERIFIED; }
uint32_t hb_perm_granted(void) { return 0xFFFFFFFFu; }
/* The scope and the token are the REAL ones, linked from the tree: no token is installed, so the scope answers
 * false - the device with no engagement the defect was found on. */
hb_clock_t hb_time_clock(void) { return HB_CLOCK_UNSET; }
hb_result_t hb_crypto_verify_msg(const void *m, size_t mn, const uint8_t *sig, size_t sn, uint32_t key_id)
{ (void)m; (void)mn; (void)sig; (void)sn; (void)key_id; return HB_ERR; }

hb_result_t hb_evidence_write(const char *k, const void *b, size_t n) { (void)k; (void)b; (void)n; return HB_OK; }
void hb_event_publish_simple(int e, int a, int b) { (void)e; (void)a; (void)b; }

#ifdef HB_HOST_BUILD
void hb_lock_presence_age_for_test(uint32_t ms);
#endif

int main(void)
{
    /* 1. Presence proved, then the effect: allowed. This is the branch Q586 closed could not reach, because the runner
     * asked for a scope token and the scope stage refused it. */
    hb_lock_presence_note();
    expect("presence proved allows a presence effect",
           hb_gate_check_target(HB_EFFECT_LOCK_SET, 0, HB_AUTH_NONE), HB_GATE_ALLOW);

    /* 2. The window is real: the same call, an hour later, refused on the state. A flag with a comment would
     * still be saying yes here. */
    hb_lock_presence_age_for_test(HB_LOCK_PRESENCE_WINDOW_MS + 1000);
    expect("presence that lapsed refuses",
           hb_gate_check_target(HB_EFFECT_LOCK_SET, 0, HB_AUTH_NONE), HB_GATE_REFUSED_AUTHORITY);
    hb_lock_presence_age_for_test(HB_LOCK_PRESENCE_WINDOW_MS - 1000);
    expect("presence inside the window allows",
           hb_gate_check_target(HB_EFFECT_LOCK_SET, 0, HB_AUTH_NONE), HB_GATE_ALLOW);

    /* 3. The device locking ends presence: a fact, not an inference. */
    hb_lock_presence_note();
    expect("presence before the device locks", hb_gate_check_target(HB_EFFECT_LOCK_SET, 0, HB_AUTH_NONE),
           HB_GATE_ALLOW);
    hb_lock_presence_clear();
    expect("the device locking ends presence",
           hb_gate_check_target(HB_EFFECT_LOCK_SET, 0, HB_AUTH_NONE), HB_GATE_REFUSED_AUTHORITY);

    /* 4. The kind, both ways. A token offered to a presence effect is refused even with presence proved, and
     * presence offered to a token effect is refused even with a scope - which is the direction that would let a
     * typed yes satisfy ERASE. */
    hb_lock_presence_note();
    expect("a token offered to a presence effect is the wrong kind",
           hb_gate_check_target(HB_EFFECT_LOCK_SET, 0, HB_AUTH_SCOPE_TOKEN), HB_GATE_REFUSED_AUTHORITY);
    expect("presence offered to a token effect is the wrong kind",
           hb_gate_check_target(HB_EFFECT_ERASE, 0, HB_AUTH_NONE), HB_GATE_REFUSED_AUTHORITY);
    expect("the management token is not a presence authority either",
           hb_gate_check_target(HB_EFFECT_LOCK_SET, 0, HB_AUTH_MANAGEMENT_TOKEN), HB_GATE_REFUSED_AUTHORITY);

    /* 5. And nothing else changed for the token effects: with no scope they are still refused at the scope
     * stage, not at the authority stage. */
    expect("a token effect with no scope is refused on the scope",
           hb_gate_check_target(HB_EFFECT_ERASE, 0, HB_AUTH_SCOPE_TOKEN), HB_GATE_REFUSED_SCOPE);

    printf("test_gate_presence: %d of %d checks\n", checks - fails, checks);
    return fails ? 1 : 0;
}
