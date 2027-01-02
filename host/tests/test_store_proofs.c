// deps: ../../components/qareen/src/core/hb_baseline.c ../../components/qareen/src/core/hb_detect.c ../../components/qareen/src/core/hb_rsn.c ../../components/qareen/src/core/hb_console.c ../../components/qareen/src/core/hb_trust.c ../../components/qareen/src/core/hb_console_readonly.c ../../components/qareen/src/core/hb_lock.c ../../components/qareen/src/core/hb_effect.c ../../components/qareen/src/core/hb_evidence.c ../../components/qareen/src/core/hb_ckpt.c ../tests/stub_sys_date.c ../../components/qareen/src/core/hb_chain.c ../../components/qareen/src/core/hb_crypto.c ../../components/qareen/src/core/hb_store.c ../../components/qareen/src/core/hb_log.c ../../components/qareen/interfaces/hb_radio.c ../tests/stub_hal.c ../tests/stub_sys_delay.c ../../components/qareen/src/core/hb_record.c ../../components/qareen/src/core/hb_seal.c ../../components/qareen/src/core/hb_seal_key_names.c ../../components/qareen/src/core/hb_gate.c ../../components/qareen/src/core/hb_gate_record.c ../../components/qareen/src/core/hb_scope.c ../../components/qareen/src/core/hb_token.c ../../components/qareen/src/core/hb_perm.c ../../components/qareen/src/core/hb_card.c
// libs: mbedcrypto
// defines: -DHB_SEAL_TEST_KEY
// Q386 closed: the console's lock proofs read the flag the write had just set.
//
// `lock set` and `lock clear` proved themselves by reading hb_lock_is_set() - the static hb_lock_set() had
// just assigned - so the proof could only confirm the assignment. A store that accepted the write and kept
// nothing produced a green proof, and the device came back after a restart with the PIN it said it had
// removed (or without the one it said it had set).
//
// The plant is the write that does not land, not a corrupted read: stub_config_drop_writes() makes the store
// answer HB_OK and keep nothing, which is the fault a proof of a write exists to catch. Both directions, so a
// proof that is red for some other reason cannot pass for this one.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include "hb_console.h"
#include "hb_effect.h"
#include "hb_netmgr.h"
#include "hb_lock.h"
#include "hb_evidence.h"
#include "hb_store.h"
#include "hb_config.h"
#include "hb_gate.h"
void hb_event_publish_simple(int e, int a, int b) { (void)e; (void)a; (void)b; }
#include "hb_scope.h"
#include "hb_boottrust.h"
#include "hb_token.h"
#include "hb_sys.h"
#include "hb_time.h"
#include "hb_perm.h"
#include "hb_trust.h"
#include "hb_ckpt.h"
#include "hb_chain.h"
#include "hb_detect.h"
#include "stub_hal.h"


/* Audit item 11, second reading: "refused" is not the assertion. A negative check that compares against HB_OK
 * alone is satisfied by a missing card exactly as well as by the dropped write it was written for - and this
 * suite was, for a while: the trust record could not be written at all, so every refusal below was the card's
 * and the four-key logic could have been deleted without turning one of them red. Each refusal now names the
 * sentence it must carry. */
static bool refused_with(const char *want)
{
    const char *why = hb_trust_last_refusal();
    return why && want && strstr(why, want) != NULL;
}

static int s_pass, s_fail;
static void check(const char *name, bool got, bool want)
{
    if (got == want) s_pass++;
    else { s_fail++; printf("FAIL %s: got %d want %d\n", name, (int)got, (int)want); }
}

/* The console's other dependencies, stubbed, exactly as test_console_gate does: this suite asks what the lock
 * proof observed, not whether the gate or the boot decision is right, and a test that links half the component
 * to ask one question hides which of them refused. The gate is stubbed to allow for the same reason: with the
 * real gate every write stops at "no valid scope token" and the proof is unreachable. */
hb_boot_state_t hb_boot_trust_state(char *why, size_t wn) { (void)why; (void)wn; return (hb_boot_state_t)0; }
const char *hb_boot_state_name(hb_boot_state_t s) { (void)s; return "ok"; }
/* Q588: the gate is the REAL one now. It used to be stubbed to ALLOW here, with the reason written above it -
 * "with the real gate every write stops at no valid scope token and the proof is unreachable" - which meant this
 * suite had never run the gate the device runs. The real gate allows a lock write only while presence is proved,
 * so the suite proves presence where a person would and asserts the refusal where a person would not. */
const hb_sys_state_t *hb_sys_state(void) { static hb_sys_state_t st; return &st; }
const char *hb_sys_time_str(void) { return "--:--"; }
hb_clock_t hb_time_clock(void) { return HB_CLOCK_UNSET; }
void vTaskDelay(uint32_t t) { (void)t; }

/* The console references these from its network commands; this suite drives the lock commands only. */
hb_result_t hb_netmgr_effect_ap_on(void *ctx, hb_effect_proof_t *p) { (void)ctx; (void)p; return HB_OK; }
hb_result_t hb_netmgr_effect_ap_off(void *ctx, hb_effect_proof_t *p) { (void)ctx; (void)p; return HB_OK; }
hb_result_t hb_netmgr_effect_xfer_on(void *ctx, hb_effect_proof_t *p) { (void)ctx; (void)p; return HB_OK; }
hb_result_t hb_netmgr_effect_xfer_off(void *ctx, hb_effect_proof_t *p) { (void)ctx; (void)p; return HB_OK; }
const char *hb_netmgr_ap_ssid(void) { return "hb-test"; }
const char *hb_netmgr_token(void) { return "tok"; }
bool hb_netmgr_ap_running(void) { return false; }
bool hb_netmgr_xfer_enabled(void) { return false; }
hb_result_t hb_netmgr_join(const char *ssid, const char *pass) { (void)ssid; (void)pass; return HB_OK; }

int main(void)
{
    const char *root = "/tmp/hb-store-proofs";
    char cmd[512];
    snprintf(cmd, sizeof cmd, "rm -rf %s && mkdir -p %s/cases", root, root);
    if (system(cmd) != 0) { printf("cannot prepare %s\n", root); return 1; }
    setenv("HB_CARD_ROOT", root, 1);
    hb_evidence_init();

    /* The store is the destination, and it works: the set's proof says so and the store holds a hash. */
    hb_console_line("unlock 0000");
    hb_console_line("lock set 1234");
    check("with a working store the set's proof is green", hb_console_last_proved(), true);
    check("and the proof names the store, not the RAM flag",
          strstr(hb_console_last_proof_value(), "store_lock_is_set=1") != NULL, true);
    check("the store holds a hash", hb_lock_store_is_set(), true);
    check("and the device agrees", hb_lock_is_set(), true);

    /* The plant: the store takes the write and keeps nothing. The proof must go red, and the two states must
     * not move - the RAM flag is not allowed to report a clear the store refused. */
    stub_config_drop_writes(true);
    hb_console_line("lock clear 1234");
    check("a clear the store drops leaves the proof red", hb_console_last_proved(), false);
    check("and the PIN is still in the store", hb_lock_store_is_set(), true);
    check("and the device still reports it set", hb_lock_is_set(), true);

    /* The other direction of the same fault, on the set: a PIN that never landed must not be reported as
     * set, and the proof must say so. */
    stub_config_erase();
    hb_lock_init();
    hb_console_line("lock set 5678");
    check("a set the store drops leaves the proof red", hb_console_last_proved(), false);
    check("and nothing is in the store", hb_lock_store_is_set(), false);
    check("and the device does not claim a PIN it does not have", hb_lock_is_set(), false);

    /* With the store working again the same two commands go green, so the red above is the store and not a
     * proof that is broken for both answers. */
    stub_config_drop_writes(false);
    hb_console_line("lock set 5678");
    check("with the store working the set's proof is green again", hb_console_last_proved(), true);
    hb_console_line("lock clear 5678");
    check("and the clear's proof is green", hb_console_last_proved(), true);
    check("and the store is empty", hb_lock_store_is_set(), false);

    /* Q373 closed: the transfer switch's proof asks the same question of the store, and it is one inline function so
     * the question can be run here - the switch itself is device-only code (src/net is not in the host build),
     * and a proof that lives only there cannot be pointed at a store that drops the write. */
    check("transfer: a stored on reads as stored", (hb_config_set_bool("xfer_on", true), hb_netmgr_xfer_stored(true)), true);
    check("transfer: and a stored off is not on", (hb_config_set_bool("xfer_on", false), hb_netmgr_xfer_stored(true)), false);
    stub_config_erase();
    stub_config_drop_writes(true);
    check("transfer: a store that drops the write is not a stored on",
          (hb_config_set_bool("xfer_on", true), hb_netmgr_xfer_stored(true)), false);
    check("transfer: nor a stored off", hb_netmgr_xfer_stored(false), false);
    stub_config_drop_writes(false);

    /* Audit item 9: the permission layer wrote the mask to the store, dropped the answer and returned success. A
     * store that accepts the write and keeps nothing left the switch on the glass and the grant gone at the next
     * boot, with the caller told it worked. The mask must not move when the store did not take it. */
    stub_config_erase();
    hb_perm_revoke_all();
    stub_config_drop_writes(true);
    check("a grant the store drops is not reported as done", hb_perm_grant(HB_PERM_NET_READ) != HB_OK, true);
    check("and the mask did not move", hb_perm_check(HB_PERM_NET_READ), false);
    stub_config_drop_writes(false);
    check("with the store working the grant is done", hb_perm_grant(HB_PERM_NET_READ) == HB_OK, true);
    check("and the mask moved", hb_perm_check(HB_PERM_NET_READ), true);
    check("and the store holds it", hb_config_get_i32("perm_mask", 0) == (int32_t)HB_PERM_NET_READ, true);
    stub_config_drop_writes(true);
    check("a revoke the store drops is not reported as done", hb_perm_revoke(HB_PERM_NET_READ) != HB_OK, true);
    check("and the grant is still there", hb_perm_check(HB_PERM_NET_READ), true);
    check("a revoke-all the store drops is not reported as done",
          (hb_perm_revoke_all(), hb_perm_check(HB_PERM_NET_READ)), true);
    stub_config_drop_writes(false);
    hb_perm_revoke_all();
    check("and with the store working it is cleared", hb_perm_check(HB_PERM_NET_READ), false);

    /* Audit items 10 and 11 ask the same question of one key each, and the rule is the same function: a value the
     * store did not keep is not a value that was written. */
    stub_config_erase();
    stub_config_drop_writes(true);
    check("a bool the store drops is not a proven write",
          hb_config_set_bool_proven("motion", false) != HB_OK, true);
    check("a string the store drops is not a proven write",
          hb_config_set_str_proven("trust.fp", "AA:BB") != HB_OK, true);
    check("an int the store drops is not a proven write",
          hb_config_set_i32_proven("trust.when", 7) != HB_OK, true);
    stub_config_drop_writes(false);
    /* A value longer than the read-back buffer is the case that matters: the store keeps it whole and the proof
     * has to say so. A fixed 128 here read a real signing key back truncated and reported the store corrupt. */
    {
        static char big[200 + 1];
        memset(big, 'A', 200);
        big[200] = 0;
        check("a 200-byte value is a proven write when the store keeps it",
              hb_config_set_str_proven("trust.pem", big) == HB_OK, true);
        static char huge[3000 + 1];
        memset(huge, 'A', 3000);
        huge[3000] = 0;
        check("a value past the store's limit is refused as an argument, not as a corrupt store",
              hb_config_set_str_proven("trust.pem", huge) == HB_ERR_ARG, true);
    }
    check("and each of them is one when the store keeps it",
          hb_config_set_bool_proven("motion", false) == HB_OK &&
          hb_config_set_str_proven("trust.fp", "AA:BB") == HB_OK &&
          hb_config_set_i32_proven("trust.when", 7) == HB_OK, true);

    /* Each iteration erases the store, and the store holds the case counter: without clearing the card too, the
     * next offer opens case 00000000-0001 again and files the same trust-key-<fp>.txt into it, which the writer
     * refuses as ALREADY_RECORDED - a true refusal about a card this suite made stale, not the fault under test.
     * cases/ itself stays: the formatted volume carries it, and hb_evidence_case_begin mkdirs only the case
     * directory under it, so removing the parent makes the open fail for a reason that is the fixture's. */
    #define CARD_CLEAR() do { \
        char _c[160]; \
        snprintf(_c, sizeof _c, "rm -rf %s/cases/* %s/chain", root, root); \
        if (system(_c) != 0) { printf("cannot clear %s\n", root); return 1; } \
    } while (0)

    /* Audit item 11: four keys are written and the old proof read one of them back, so a store that kept the key
     * and dropped the fingerprint and the key id reported the device as trusting a key it could not name. The
     * state must not move to trusted unless the store holds all four. */
    stub_config_erase();
    CARD_CLEAR();
    hb_evidence_init();   /* forget the case whose directory the clear removed, as a reboot would */
    hb_trust_init();
    stub_config_drop_writes(true);
    /* The case opens and its package lands on the card; what the store drops is the four trust values, so the
     * refusal names them. Measured, not assumed: with every write dropped the offer is refused at store(), and
     * the case sentence is only for a store that cannot keep the case. */
    check("a key offered to a store that drops the write is refused for the store, not for anything else",
          hb_trust_offer(1, "-----BEGIN PUBLIC KEY-----\nAA\n-----END PUBLIC KEY-----\n", true) != HB_OK &&
          refused_with("did not keep every value"), true);
    check("and the device does not report it trusted", hb_trust_state() != HB_TRUST_TRUSTED, true);
    stub_config_drop_writes(false);

    /* The fault the row is actually about: the store takes the key and drops one of the other three, which is what a
     * partition that fills after the first write does. The old proof read the key back, found it, and reported the
     * device as trusting a key it could not name - no fingerprint, no key id, and the next boot reading the same. */
    static const char *const DROPPED[] = { "trust.fp", "trust.id", "trust.when" };
    for (size_t i = 0; i < sizeof DROPPED / sizeof DROPPED[0]; i++) {
        stub_config_erase();
        CARD_CLEAR();
        hb_evidence_init();
        stub_config_drop_writes_for(DROPPED[i]);
        hb_trust_init();
        check("a key whose store dropped one of its four values is refused for that reason",
              hb_trust_offer(1, "-----BEGIN PUBLIC KEY-----\nAA\n-----END PUBLIC KEY-----\n", true) != HB_OK &&
              refused_with("did not keep every value"), true);
        check("and the device does not report it trusted", hb_trust_state() != HB_TRUST_TRUSTED, true);
        stub_config_drop_writes_for("");
    }
    stub_config_erase();
    CARD_CLEAR();
    hb_evidence_init();
    hb_trust_init();
    {
        const hb_result_t r = hb_trust_offer(1, "-----BEGIN PUBLIC KEY-----\nAA\n-----END PUBLIC KEY-----\n", true);
        if (r != HB_OK) printf("  the offer was refused: %s\n", hb_trust_last_refusal() ? hb_trust_last_refusal() : "(no sentence)");
        check("and with a store that keeps all four the key is accepted", r == HB_OK, true);
    }
    check("and the device reports it trusted", hb_trust_state() == HB_TRUST_TRUSTED, true);
    stub_config_erase();
    hb_trust_init();

    /* The card filling mid-write, and the failure that must not be answered as one. hb_store_out_of_space is the one
     * owner of that question; the four cases below are the two that make it true and the two that keep it from saying
     * it when the write failed for another reason. */
    check("a write the filesystem refused with ENOSPC is the card filling",
          hb_store_out_of_space(ENOSPC, HB_ROOM_OK), true);
    check("and a write that failed with no errno on a volume measured full is the same answer from the other side",
          hb_store_out_of_space(0, HB_ROOM_FULL), true);
    check("and a volume measured short of what this write needed is the same answer again",
          hb_store_out_of_space(0, HB_ROOM_SHORT), true);
    check("a permission failure on a volume with room is not the card filling - the operator would delete files that "
          "were never the problem", hb_store_out_of_space(EACCES, HB_ROOM_OK), false);
    check("and a volume nobody could measure is neither room nor full, so it does not get the full-card sentence",
          hb_store_out_of_space(0, HB_ROOM_UNMEASURED), false);

    printf("test_store_proofs: %d checks, %d failures\n", s_pass + s_fail, s_fail);
    return s_fail ? 1 : 0;
}
