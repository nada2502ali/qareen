// deps: ../../components/qareen/src/core/hb_gate.c ../../components/qareen/src/core/hb_gate_record.c ../../components/qareen/src/core/hb_scope.c ../../components/qareen/src/core/hb_token.c ../tests/stub_hal.c ../tests/stub_log.c
// libs: mbedcrypto
// Item 3: what the authorisation record says about a target the gate refused.
//
// Item 3's own example was a target outside the token's network: the gate must refuse it, and the record must say
// so. Until the mapping was lifted out of the device-only block (316394d) a host suite could not see the record at
// all, so the example could not be written down anywhere a build would run it. It can now.
//
// What this suite proves: the real hb_gate_check_target() refuses a real target on a real scope, and the real
// mapping produces a record that names that target and that refusal, and the real builder fits it in the buffer.
//
// What it cannot prove yet, stated here so a green line is not read as more than it is: separating "outside the
// token's network" from "no token at all" needs a signed token, and installing one goes through
// hb_scope_install_token(), which verifies first. test_token.c carries the signing fixture. Until that fixture is
// linked here, the refusal below is REFUSED_SCOPE for both reasons at once and the suite does not claim which.
//
// The same missing token is why the call with no target named reads as the scope row here: the effects that need a
// target are all register-refused, so the gate never reaches a target check for them (a closed finding - that refusal row is
// gone now, and host/tests/test_gate.c holds the coupling that replaces it). This suite asserts what the record
// carries for an unnamed target and not which row refused it.
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include "hb_gate.h"
#include "hb_scope.h"
#include "hb_time.h"
#include "hb_boottrust.h"
#include "hb_perm.h"
#include "hb_event.h"
#include "hb_crypto.h"
#include "hb_evidence.h"

/* Q586 closed: the gate re-derives presence from the lock, and this suite asks what the record says about a refused
 * target. The lock is a neighbour with its own suites; the presence it would report is not what is under test
 * here, and saying so is better than linking a module whose state this suite never sets. */
void hb_lock_presence_note(void) { }
void hb_lock_presence_clear(void) { }
bool hb_lock_presence_proved(uint32_t window_ms) { (void)window_ms; return false; }

/* The services this suite is not testing. Named, so a reader can see what was replaced: the boot state, the
 * operator's permissions and the clock's source are inputs to the gate's decision here, not subjects of it. The
 * clock's value comes from stub_hal.c, which already answers it. */
hb_boot_state_t hb_boot_trust_state(char *why, size_t wn) { if (wn) why[0] = '\0'; return HB_BOOT_VERIFIED; }
uint32_t hb_perm_granted(void) { return 0xFFFFFFFFu; }
/* Q321 closed: the scope reaches a record path now; this suite is about the gate's refusal, so the record is a no-op
 * that answers yes. */
hb_result_t hb_evidence_write(const char *filename, const void *data, size_t len, const char *source,
                              char *out_sha, size_t sha_len)
{
    (void)filename; (void)data; (void)len; (void)source;
    if (out_sha && sha_len) out_sha[0] = 0;
    return HB_OK;
}

hb_clock_t hb_time_clock(void) { return HB_CLOCK_SNTP; }
hb_result_t hb_event_publish_simple(hb_ev_type_t t, uint32_t a, uint32_t b)
{ (void)t; (void)a; (void)b; return HB_OK; }
hb_result_t hb_crypto_verify_msg(const void *m, size_t l, const uint8_t *sig, size_t sl, uint32_t k)
{ (void)m; (void)l; (void)sig; (void)sl; (void)k; return HB_ERR_MANIFEST_KEY; }

static int s_pass, s_fail;
static void check(const char *what, bool ok)
{
    if (ok) s_pass++;
    else { s_fail++; printf("  FAIL %s\n", what); }
}

/* The same shape the gate's callers pass: the network order value of the address, built here so the suite does not
 * depend on a socket header to say which address it means. */
static uint32_t ip_be(const char *dotted)
{
    unsigned a = 0, b = 0, c = 0, d = 0;
    if (sscanf(dotted, "%u.%u.%u.%u", &a, &b, &c, &d) != 4) return 0;
    return (uint32_t)((a << 24) | (b << 16) | (c << 8) | d);
}

int main(void)
{
    static const hb_gate_env_t env = {
        .lock_set = true,
        .free_kb = 4096,
        .token = "tok-7",
        .operator_name = "operator",
        .scope = "10.0.0.0/8",
        .case_id = "00000000-0001",
        .mode = "expiry",
        .clock = "sntp",
        .time_unix = 1765000000,
        .monotonic_ms = 123456,
        .boot_id = 7,
    };
    char rec[HB_GATE_REC_CAP];

    hb_scope_init();
    check("a scope begins over 10.0.0.0/8", hb_scope_begin("test", "lab", "10.0.0.0/8", 30) == HB_OK);

    /* The out-of-scope target: outside the scope that is open, and named by the caller. */
    const uint32_t outside = ip_be("203.0.113.9");
    const hb_gate_decision_t d = hb_gate_check_target(HB_EFFECT_SCOPED_APP, outside, HB_AUTH_SCOPE_TOKEN);
    printf("  out-of-scope decision: %s\n", hb_gate_decision_name(d));
    check("a target outside the scope is refused", d != HB_GATE_ALLOW);
    check("and it is refused by the scope row, not the register", d == HB_GATE_REFUSED_SCOPE);

    const hb_gate_record_fields_t f =
        hb_gate_record_fields_from(HB_EFFECT_SCOPED_APP, d, "203.0.113.9", HB_BOOT_VERIFIED,
                                   HB_AUTH_SCOPE_TOKEN, &env);
    check("the record names the decision the gate made", strcmp(f.decision, hb_gate_decision_name(d)) == 0);
    check("the record's decision reads as a refusal", strstr(f.decision, "refus") != NULL);
    check("the record names the target that was refused", strcmp(f.target, "203.0.113.9") == 0);
    check("the record names the scope it was judged against", strcmp(f.scope, "10.0.0.0/8") == 0);
    check("the record names the token, not just that one was installed", strcmp(f.token, "tok-7") == 0);
    check("the record names the case the refusal belongs to", strcmp(f.case_id, "00000000-0001") == 0);

    const size_t n = hb_gate_record_build(rec, sizeof rec, &f);
    check("the refusal fits the record buffer", n > 0 && n < sizeof rec);
    check("and the built line carries the target", strstr(rec, "203.0.113.9") != NULL);
    check("and the built line carries the decision", strstr(rec, hb_gate_decision_name(d)) != NULL);
    printf("  refusal line: %s\n", rec);

    /* The other direction, from the gate and not from the fixture: an effect with no target, offered the authority
     * that does not name one, is allowed - so the assertion above is about this refusal and not about a gate that
     * refuses everything. */
    const hb_gate_decision_t a = hb_gate_check(HB_EFFECT_RADIO_RX, HB_AUTH_PASSIVE);
    printf("  passive receive decision: %s\n", hb_gate_decision_name(a));
    check("a passive receive is allowed", a == HB_GATE_ALLOW);
    const hb_gate_record_fields_t fa =
        hb_gate_record_fields_from(HB_EFFECT_RADIO_RX, a, "", HB_BOOT_VERIFIED, HB_AUTH_PASSIVE, &env);
    check("and its record says allowed", strcmp(fa.decision, hb_gate_decision_name(a)) == 0);
    const size_t na = hb_gate_record_build(rec, sizeof rec, &fa);
    check("the allow fits the record buffer", na > 0 && na < sizeof rec);
    check("and its built line carries no target", strstr(rec, "203.0.113.9") == NULL);

    /* Q417's other half: an effect that acts on a network target and is given none. With no valid token the gate
     * never gets that far - the scope row is decided first - so what is asserted here is what the record carries,
     * and the fact that the two refusals are indistinguishable without a token is in the header, not hidden by an
     * assertion that would pass either way. */
    const hb_gate_decision_t none = hb_gate_check_target(HB_EFFECT_SCOPED_APP, 0, HB_AUTH_SCOPE_TOKEN);
    printf("  no-target decision: %s\n", hb_gate_decision_name(none));
    check("an unnamed target is still refused", none != HB_GATE_ALLOW);
    const hb_gate_record_fields_t fn =
        hb_gate_record_fields_from(HB_EFFECT_SCOPED_APP, none, NULL, HB_BOOT_VERIFIED, HB_AUTH_SCOPE_TOKEN, &env);
    check("and its record carries no target rather than a stale one", fn.target[0] == '\0');

    /* An absent environment is visible as absent: a field with no value says "none" instead of an empty string that
     * a reader cannot tell from a field nobody filled. */
    const hb_gate_record_fields_t fz =
        hb_gate_record_fields_from(HB_EFFECT_SCOPED_APP, d, "203.0.113.9", HB_BOOT_VERIFIED,
                                   HB_AUTH_SCOPE_TOKEN, NULL);
    check("a missing token says none", strcmp(fz.token, "none") == 0);
    check("a missing case says none", strcmp(fz.case_id, "none") == 0);
    check("and the decision still survives a missing environment", strcmp(fz.decision, f.decision) == 0);

    printf("test_gate_out_of_scope: %d passed, %d failed\n", s_pass, s_fail);
    return s_fail == 0 ? 0 : 1;
}
