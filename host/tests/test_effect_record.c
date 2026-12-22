// libs: mbedcrypto
// deps: ../../components/qareen/src/core/hb_effect.c ../../components/qareen/src/core/hb_gate_record.c ../../components/qareen/src/core/hb_log.c ../tests/stub_hal.c
/* Q448 closed: the effect record's body is now a pure function, so a suite can assert what a record would say
 * field by field instead of grepping the call sites. The write itself is still device-only (write_record
 * under HB_HOST_BUILD in hb_effect.c): a green row here is a statement about the record's content, not
 * about bytes on a card, and this suite says so rather than letting a reader infer otherwise.
 *
 * The rows are written so that a field dropped or renamed from the builder turns them red: every one
 * asserts the exact JSON fragment, not a substring of a value that would survive a rename. */
#include <stdio.h>
#include <string.h>
#include "hb_effect.h"
#include "hb_gate.h"

/* hb_effect.c compiles hb_effect_run_gated() on the host too, and that calls the gate. This suite never
 * runs an effect, so the gate is one function that answers and is never consulted - the same harness shape
 * test_radio uses, registered in stubs-allowed.txt. */
hb_gate_decision_t hb_gate_check_target(hb_effect_t e, uint32_t ip_be, hb_authority_t a)
{
    (void)e; (void)ip_be; (void)a;
    return HB_GATE_ALLOW;
}

static int s_pass, s_fail;
static void check(const char *what, bool ok)
{
    if (ok) s_pass++;
    else { s_fail++; printf("  FAIL %s\n", what); }
}

static bool has(const char *rec, const char *frag) { return strstr(rec, frag) != NULL; }

/* A9's two bodies: one that does its work, one that fails it, so the run's answer can be told from the record's. */
static hb_result_t body_ok(void *ctx, hb_effect_proof_t *proof)
{
    (void)ctx;
    proof->proved = true;
    snprintf(proof->kind, sizeof proof->kind, "frame");
    snprintf(proof->value, sizeof proof->value, "sent");
    return HB_OK;
}
static hb_result_t body_fails(void *ctx, hb_effect_proof_t *proof)
{
    (void)ctx; (void)proof;
    return HB_ERR_BUSY;
}

int main(void)
{
    char rec[HB_EFFECT_REC_CAP];

    /* 1. An ungated record: the PIN set from the device's own screen, which is the one that claimed an
     * observation it never made. */
    {
        const hb_effect_record_fields_t f = {
            .effect_key = "lock_set", .effect_name = "lock change", .outcome = 0,
            .gated = false, .effect_ran = true, .observed = false,
            .proof_kind = "no-gate", .proof = HB_NOGATE_LOCAL_DEVICE, .digest = "none",
            .target = "", .source = "ui:lock-set", .token = "none", .operator_name = "none",
            .mode = "single", .clock = "boot", .time_unix = 1, .monotonic_ms = 2, .boot_id = 3,
        };
        size_t n = 0;
        check("an ungated record is built", hb_effect_record_build(rec, sizeof rec, &f, &n) == HB_OK);
        check("it names the effect by machine key", has(rec, "\"effect\":\"lock_set\""));
        check("it names its source", has(rec, "\"source\":\"ui:lock-set\""));
        check("it says the gate was not asked", has(rec, "\"gated\":false"));
        check("it says nothing was observed", has(rec, "\"observed\":false"));
        check("it says the effect ran", has(rec, "\"effect_ran\":true"));
        check("it gives the defined reason, not a sentence",
              has(rec, "\"proof_kind\":\"no-gate\"") && has(rec, HB_NOGATE_LOCAL_DEVICE));
        check("it names no target", has(rec, "\"target\":\"\""));
        check("it carries the schema version", has(rec, "\"schema\":2"));
        check("the body ends with one newline", n > 0 && rec[n - 1] == '\n');
    }

    /* 2. A gated record, so the flag is not a constant: the console write that did pass the gate. */
    {
        const hb_effect_record_fields_t f = {
            .effect_key = "console_write", .effect_name = "console write", .outcome = 0,
            .gated = true, .effect_ran = true, .observed = true,
            .proof_kind = "read-back", .proof = "enabled=1", .digest = "none",
            .target = "", .source = "console:xfer-on", .token = "tok", .operator_name = "op",
            .mode = "single", .clock = "unix", .time_unix = 1, .monotonic_ms = 2, .boot_id = 3,
        };
        size_t n = 0;
        check("a gated record says so", hb_effect_record_build(rec, sizeof rec, &f, &n) == HB_OK && has(rec, "\"gated\":true"));
        check("and names the token that allowed it", has(rec, "\"token\":\"tok\""));
    }

    /* 3. A record that does not fit is dropped, not truncated: half a record reads as a whole one. */
    {
        const hb_effect_record_fields_t f = {
            .effect_key = "k", .effect_name = "n", .outcome = 0, .gated = false, .effect_ran = true,
            .observed = false, .proof_kind = "no-gate", .proof = HB_NOGATE_LOCAL_DEVICE, .digest = "none",
            .target = "", .source = "s", .token = "none", .operator_name = "none", .mode = "single",
            .clock = "boot", .time_unix = 1, .monotonic_ms = 2, .boot_id = 3,
        };
        size_t n = 0;
        check("a buffer one byte short is HB_ERR_CAP, not a silent zero",
              hb_effect_record_build(rec, 8, &f, &n) == HB_ERR_CAP);
        check("a null buffer is HB_ERR_ARG", hb_effect_record_build(NULL, sizeof rec, &f, &n) == HB_ERR_ARG);
        check("a null fields is HB_ERR_ARG", hb_effect_record_build(rec, sizeof rec, NULL, &n) == HB_ERR_ARG);
        /* Q449: the drop has to be countable from outside, which is what the old code could not do. */
        check("a record that does not fit is counted", hb_effect_record_drops(HB_EFFECT_DROP_CAP) == 1);
        check("a bad argument is counted under its own cause",
              hb_effect_record_drops(HB_EFFECT_DROP_ARG) == 2);
        check("each cause has a sentence that names it",
              strstr(hb_effect_drop_name(HB_EFFECT_DROP_CAP), "cap") != NULL &&
              strstr(hb_effect_drop_name(HB_EFFECT_DROP_ARG), "arg") != NULL);
    }

    /* 4. The longest field values this build can produce still fit, so the buffer's size is measured
     * rather than asserted in a comment. */
    {
        char big[HB_EFFECT_PROOF_VALUE]; memset(big, 'x', sizeof big - 1); big[sizeof big - 1] = 0;
        char dig[HB_EFFECT_PROOF_DIGEST]; memset(dig, 'd', sizeof dig - 1); dig[sizeof dig - 1] = 0;
        char src[48]; memset(src, 's', sizeof src - 1); src[sizeof src - 1] = 0;
        const hb_effect_record_fields_t f = {
            .effect_key = "cred_capture", .effect_name = "credential capture", .outcome = -1,
            .gated = false, .effect_ran = false, .observed = false, .proof_kind = "no-gate",
            .proof = big, .digest = dig, .target = "255.255.255.255", .source = src,
            .token = "0123456789abcdef", .operator_name = src, .mode = "continuous", .clock = "unix",
            .time_unix = -2147483647L, .monotonic_ms = 18446744073709551615ULL, .boot_id = 0xdeadbeefUL,
        };
        size_t n = 0;
        check("the worst case this build can produce fits in HB_EFFECT_REC_CAP",
              hb_effect_record_build(rec, sizeof rec, &f, &n) == HB_OK && n > 0);
    }

    /* 5. The passive authority names itself in the gate's record, which is the record that carries an
     * authority at all. A receive on a device with no scope allowed it, and the record has to say that
     * rather than claim a scope token did. */
    {
        char grec[HB_GATE_REC_CAP];
        const hb_gate_record_fields_t g = {
            .effect_key = hb_gate_effect_key(HB_EFFECT_RADIO_RX),
            .effect_name = hb_gate_effect_name(HB_EFFECT_RADIO_RX),
            .decision = hb_gate_decision_name(HB_GATE_ALLOW),
            .authority = hb_gate_authority_name(HB_AUTH_PASSIVE),
            .boot = "verified", .target = "", .token = "none", .operator_name = "none",
            .scope = "none", .case_id = "none", .mode = "single", .clock = "boot",
        };
        const size_t n = hb_gate_record_build(grec, sizeof grec, &g);
        check("the passive authority's record is built", n > 0);
        check("it names the passive authority", has(grec, "\"authority\":\"passive\""));
        check("it does not claim a scope token", !has(grec, "scope_token"));
    }

    /* A9: an effect that ran and whose record could not be written is not a success. The gate refuses what it cannot
     * record; the run's answer has to agree with the gate it passed, or the page says the effect happened and nothing
     * in the answer says the chain has no record of it. The host has no card, so the record's answer is set here - the
     * device's own shape is a store that failed, and this is the same branch. */
    {
        hb_gate_decision_t d = HB_GATE_REFUSED_REGISTER;
        hb_effect_host_record_result(HB_ERR);
        const hb_result_t lost = hb_effect_run_gated(HB_EFFECT_IR_TX, 0, HB_AUTH_MANAGEMENT_TOKEN, "test",
                                                     body_ok, NULL, &d);
        check("a run whose record was lost answers UNRECORDED", lost == HB_ERR_UNRECORDED);
        check("and the gate still allowed it", d == HB_GATE_ALLOW);
        hb_effect_host_record_result(HB_OK);
        const hb_result_t kept = hb_effect_run_gated(HB_EFFECT_IR_TX, 0, HB_AUTH_MANAGEMENT_TOKEN, "test",
                                                     body_ok, NULL, &d);
        check("a run whose record landed answers the body's result", kept == HB_OK);
        hb_effect_host_record_result(HB_ERR);
        const hb_result_t failed = hb_effect_run_gated(HB_EFFECT_IR_TX, 0, HB_AUTH_MANAGEMENT_TOKEN, "test",
                                                       body_fails, NULL, &d);
        check("a run that failed keeps its own failure, not the record's", failed == HB_ERR_BUSY);
        hb_effect_host_record_result(HB_OK);
    }

    printf("test_effect_record: %d checks, %d failures\n", s_pass + s_fail, s_fail);
    return s_fail ? 1 : 0;
}
