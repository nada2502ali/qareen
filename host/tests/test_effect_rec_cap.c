// deps: ../../components/qareen/src/core/hb_effect.c ../../components/qareen/src/core/hb_log.c ../tests/stub_hal.c
// libs: mbedcrypto
// The effect record's buffer holds the worst case, so the drop after the action ran is unreachable.
//
// hb_effect.c's write_record() builds into HB_EFFECT_REC_CAP and, when the build does not fit, logs and returns -
// after the body has already run. The action happened, the record of it did not, and nothing later can recover it.
// The gate's authorisation record has had a static assert against its buffer since Q185 closed; this one had none, so the
// drop was a live path rather than a guard against a future field.
//
// This fills every field to the bound its type carries and requires the build to fit. The static assert beside the
// format proves the same thing at compile time; this proves the arithmetic was about the right fields.
#include <stdio.h>
#include <string.h>
#include <limits.h>
#include <stdbool.h>
#include "hb_effect.h"

static int s_pass, s_fail;
static void check(const char *what, bool ok)
{
    if (ok) s_pass++;
    else { s_fail++; printf("  FAIL %s\n", what); }
}

static const char *fill(char *buf, size_t n)
{
    memset(buf, 'x', n - 1);
    buf[n - 1] = 0;
    return buf;
}

/* The gate is not what this suite measures: it asks whether the record fits, so the gate answers allow. */
hb_gate_decision_t hb_gate_check_target(hb_effect_t e, uint32_t ip_be, hb_authority_t auth)
{
    (void)e; (void)ip_be; (void)auth;
    return HB_GATE_ALLOW;
}

int main(void)
{
    char key[16], name[41], kind[HB_EFFECT_PROOF_KIND], proof[HB_EFFECT_PROOF_VALUE];
    char digest[HB_EFFECT_PROOF_DIGEST], target[16], source[49], token[17], op[25], mode[13], clock[13];
    const hb_effect_record_fields_t f = {
        .effect_key = fill(key, sizeof key),
        .effect_name = fill(name, sizeof name),
        .outcome = INT_MIN,
        .gated = true, .effect_ran = true, .observed = true,
        .proof_kind = fill(kind, sizeof kind),
        .proof = fill(proof, sizeof proof),
        .digest = fill(digest, sizeof digest),
        .target = fill(target, sizeof target),
        .source = fill(source, sizeof source),
        .token = fill(token, sizeof token),
        .operator_name = fill(op, sizeof op),
        .mode = fill(mode, sizeof mode),
        .clock = fill(clock, sizeof clock),
        .time_unix = LONG_MIN,
        .monotonic_ms = ULLONG_MAX,
        .boot_id = (unsigned long)-1,
    };
    char rec[HB_EFFECT_REC_CAP];
    size_t n = 0;
    const hb_result_t r = hb_effect_record_build(rec, sizeof rec, &f, &n);
    check("the worst case builds", r == HB_OK);
    check("and it is not empty", n > 0);
    check("and it fits with room to spare", n < HB_EFFECT_REC_CAP);
    if (r == HB_OK) printf("  worst case %u of %u bytes\n", (unsigned)n, (unsigned)HB_EFFECT_REC_CAP);

    /* One byte short of the worst case is a record that does not fit, and the builder must say so rather than
     * truncate: a truncated record is a record that lies about what it holds. */
    size_t short_n = 0;
    const hb_result_t r2 = hb_effect_record_build(rec, n, &f, &short_n);
    check("a buffer one byte short is refused", r2 != HB_OK);
    check("and the refusal is the capacity one", r2 == HB_ERR_CAP);

    printf("test_effect_rec_cap: %d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
