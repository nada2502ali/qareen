// deps: ../../components/qareen/src/core/hb_baseline.c ../../components/qareen/src/core/hb_detect.c ../../components/qareen/src/core/hb_rsn.c ../../components/qareen/src/core/hb_console.c ../../components/qareen/src/core/hb_trust.c ../../components/qareen/src/core/hb_console_readonly.c ../../components/qareen/src/core/hb_lock.c ../../components/qareen/src/core/hb_effect.c ../../components/qareen/src/core/hb_evidence.c ../../components/qareen/src/core/hb_ckpt.c ../tests/stub_sys_date.c ../../components/qareen/src/core/hb_chain.c ../../components/qareen/src/core/hb_crypto.c ../../components/qareen/src/core/hb_store.c ../../components/qareen/src/core/hb_log.c ../../components/qareen/interfaces/hb_radio.c ../tests/stub_hal.c ../tests/stub_sys_delay.c ../../components/qareen/src/core/hb_record.c ../../components/qareen/src/core/hb_seal.c ../../components/qareen/src/core/hb_seal_key_names.c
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
#include "hb_console.h"
#include "hb_effect.h"
#include "hb_netmgr.h"
#include "hb_lock.h"
#include "hb_evidence.h"
#include "hb_config.h"
#include "hb_gate.h"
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

/* The config stub's own helpers (stub_hal.c): no header carries them, and an implicit declaration is a
 * warning rather than a check. */
void stub_config_erase(void);
void stub_config_drop_writes(bool on);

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
bool hb_scope_active(void) { return false; }
bool hb_scope_confirmed(void) { return false; }
hb_result_t hb_scope_install_token_file(const char *p) { (void)p; return HB_OK; }
const char *hb_scope_last_refusal(void) { return "not a token"; }
const hb_scope_t *hb_scope_current(void) { static hb_scope_t s; return &s; }
uint32_t hb_scope_token_effects(void) { return 0; }
uint32_t hb_perm_granted(void) { return 0; }
void hb_perm_revoke_all(void) { }
hb_gate_decision_t hb_gate_check_target(hb_effect_t e, uint32_t ip_be, hb_authority_t auth)
{
    (void)e; (void)ip_be; (void)auth;
    return HB_GATE_ALLOW;
}
hb_token_status_t hb_token_covers(const hb_token_t *t, hb_effect_t e, uint32_t ip_be,
                                  int64_t now_unix, hb_clock_t clock)
{
    (void)t; (void)e; (void)ip_be; (void)now_unix; (void)clock;
    return HB_TOKEN_OK;
}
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

    printf("test_store_proofs: %d checks, %d failures\n", s_pass + s_fail, s_fail);
    return s_fail ? 1 : 0;
}
