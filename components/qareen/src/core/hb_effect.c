#include "hb_effect.h"
#include "hb_scope.h"
#include "hb_time.h"
#include "hb_sys.h"
#include "hb_log.h"
#include <stdio.h>
#include <string.h>
#ifndef HB_HOST_BUILD
#include "hb_evidence.h"
#include "esp_timer.h"
#endif

void hb_effect_proof_set(hb_effect_proof_t *p, bool proved, const char *kind, const char *value)
{
    if (!p) return;
    p->proved = proved;
    snprintf(p->kind, sizeof p->kind, "%.15s", kind ? kind : "");
    snprintf(p->value, sizeof p->value, "%.63s", value ? value : "");
}

/* Q448 closed: the body of the record, as a pure function over the fields. Compiled on the host as well as the
 * device, so a suite can assert what a record says field by field instead of grepping the call sites. */
/* How many outcome records this boot has written; the mission page's record carries it. Defined here so the
 * writer below can count, and read by the page through hb_effect_recorded_count(). */
static uint32_t s_recorded;

static uint32_t s_drops[HB_EFFECT_DROP_COUNT];

uint32_t hb_effect_record_drops(hb_effect_drop_t why)
{
    return ((unsigned)why < (unsigned)HB_EFFECT_DROP_COUNT) ? s_drops[why] : 0;
}

const char *hb_effect_drop_name(hb_effect_drop_t why)
{
    switch (why) {
    case HB_EFFECT_DROP_CAP: return "cap: the record does not fit HB_EFFECT_REC_CAP";
    case HB_EFFECT_DROP_ARG: return "arg: a null buffer or null fields";
    default:                 return "unknown";
    }
}

/* The record's own text, named so its length can be asserted against the buffer it is built in - the shape
 * hb_gate_record.c already uses for the authorisation record, and for the same reason.
 *
 * Worst case, from the bounds the fields carry rather than from a guess: 267 characters of the format's own text,
 * every string field at its array size minus one, the integers at their widest decimal, and `source` at the longest
 * string any caller passes today (48, "scope opened from a token this device verified"). 680 of the 768 bytes.
 *
 * Without this the drop below is a live path: an action happens, the record of it does not fit, and the only
 * evidence it ever happened is a log line - the one defect in this chain that no later pass can repair. */
#define HB_EFFECT_REC_FMT \
        "{\"schema\":2,\"effect\":\"%s\",\"effect_name\":\"%s\",\"outcome\":%d," \
        "\"gated\":%s,\"effect_ran\":%s,\"observed\":%s,\"proof_kind\":\"%s\"," \
        "\"proof\":\"%s\",\"sha256\":\"%s\",\"target\":\"%s\",\"source\":\"%s\",\"token\":\"%s\"," \
        "\"operator\":\"%s\",\"mode\":\"%s\",\"clock\":\"%s\",\"time_unix\":%ld," \
        "\"monotonic_ms\":%llu,\"boot_id\":\"%08lx\"}\n"
#define HB_EFFECT_REC_VALUES_MAX 413
_Static_assert(sizeof(HB_EFFECT_REC_FMT) - 1 + HB_EFFECT_REC_VALUES_MAX <= HB_EFFECT_REC_CAP,
               "the effect record buffer must hold the worst case, or a record is dropped after the action ran");

hb_result_t hb_effect_record_build(char *out, size_t cap, const hb_effect_record_fields_t *f, size_t *len)
{
    if (len) *len = 0;
    if (!out || cap == 0 || !f) { s_drops[HB_EFFECT_DROP_ARG]++; return HB_ERR_ARG; }
    /* Q140: "proved":false with kind "no-read-back" meant the effect RAN and nothing observed it, and a
     * stranger reads "not proved" as "did not happen" - the opposite, on the field that decides whether a
     * record exonerates an operator or accuses them. So the two facts are two fields: effect_ran (the
     * effect was invoked and the call reported success) and observed (something was read back after it).
     * Neither implies the other. Q141: "schema" versions the record's shape, so a field added later cannot
     * make an old bundle ambiguous. Q140: the effect is the machine key, with the display name beside it. */
    const int n = snprintf(out, cap, HB_EFFECT_REC_FMT,
        f->effect_key, f->effect_name, f->outcome,
        f->gated ? "true" : "false",
        f->effect_ran ? "true" : "false",
        f->observed ? "true" : "false",
        f->proof_kind, f->proof, f->digest, f->target, f->source,
        f->token, f->operator_name, f->mode, f->clock,
        f->time_unix, f->monotonic_ms, f->boot_id);
    if (n <= 0 || (size_t)n >= cap) { s_drops[HB_EFFECT_DROP_CAP]++; return HB_ERR_CAP; }
    if (len) *len = (size_t)n;
    return HB_OK;
}

#ifndef HB_HOST_BUILD
static hb_result_t write_record(hb_effect_t e, uint32_t target_ip_be, const char *source,
                                hb_result_t result, const hb_effect_proof_t *proof, bool gated)
{
    const hb_scope_t *s = hb_scope_current();
    char target[16];
    target[0] = '\0';
    if (target_ip_be) {
        const uint8_t *b = (const uint8_t *)&target_ip_be;
        snprintf(target, sizeof target, "%u.%u.%u.%u", b[0], b[1], b[2], b[3]);
    }
    /* Q222: the record carries a 64-character digest as well as the proof, and a record that overflows is
     * dropped by the guard below, not truncated - so the buffer is sized for the longest record. */
    char rec[HB_EFFECT_REC_CAP];
    const hb_effect_record_fields_t f = {
        .effect_key = hb_gate_effect_key(e),
        .effect_name = hb_gate_effect_name(e),
        .outcome = (int)result,
        .gated = gated,
        .effect_ran = (result == HB_OK),
        .observed = (proof && proof->proved),
        .proof_kind = (proof && proof->kind[0]) ? proof->kind : "none",
        .proof = (proof && proof->value[0]) ? proof->value : "none",
        .digest = (proof && proof->digest[0]) ? proof->digest : "none",
        .target = target,
        .source = source ? source : "?",
        .token = s->token_installed ? s->token_id : "none",
        .operator_name = s->token_installed ? s->operator_name : "none",
        .mode = hb_scope_mode_str(),
        .clock = hb_time_source_str(),
        .time_unix = (long)hb_time_unix(),
        .monotonic_ms = (unsigned long long)(esp_timer_get_time() / 1000),
        .boot_id = (unsigned long)hb_boot_id(),
    };
    size_t n = 0;
    const hb_result_t br = hb_effect_record_build(rec, sizeof rec, &f, &n);
    if (br != HB_OK) {
        /* Q449: this used to return in silence, and the record it dropped was the only evidence the action
         * happened. The line names which cause, and the builder's counter makes it countable from outside. */
        HB_LOGE("effect", "outcome record dropped (%s) - the audit trail lost an entry",
                hb_effect_drop_name(br == HB_ERR_CAP ? HB_EFFECT_DROP_CAP : HB_EFFECT_DROP_ARG));
        return br;
    }
    /* Q142: the name is derived from the record's digest inside hb_evidence_write. */
    const hb_result_t r = hb_evidence_write("effect", rec, (size_t)n, source ? source : "effect", NULL, 0);
    /* Q199: this said "not written (-43)" for a record that was already there - the same
     * false-refusal class as the gate, in a log line. A duplicate is a record that exists. */
    if (r == HB_ERR_ALREADY_RECORDED) {
        HB_LOGI("effect", "outcome record already present for these exact bytes");
        return HB_OK;
    }
    /* Q361 closed: no card is not a failed record - the gate's own rule for the authorisation record
     * (hb_gate.c's RECORD_NO_CARD) is that the decision stands and the record is absent, and a
     * reader sees the absence from the card. Every other code is a record that was meant to be
     * written and is not, and the caller that has no gate has to be able to refuse on it. */
    if (r == HB_ERR_NO_HW) return HB_OK;
    if (r != HB_OK) {
        HB_LOGE("effect", "outcome record not written: %s", hb_result_name(r));
        return r;
    }
    s_recorded++;
    return HB_OK;
}
#endif

/* How many outcome records this boot has actually written. The mission page's record carries it, because "what
 * the device observed" includes what it did, and a reader counting effects in the chain should not have to take the
 * page's word for the number. A duplicate (the same bytes already recorded) is not a second record and is not
 * counted. */
uint32_t hb_effect_recorded_count(void) { return s_recorded; }

/* Q146: an action that happened WITHOUT passing the gate - the recovery console's restart,
 * which exists for the case where the device cannot verify itself and therefore has no gate
 * to ask. It writes the same record with "gated":false rather than a record that looks
 * authorised. A record that says "allowed" about an action nothing allowed is worse than no
 * record, because it reads as permission. */
hb_result_t hb_effect_record_ungated(hb_effect_t e, uint32_t target_ip_be, const char *source,
                                     hb_result_t result, const hb_effect_proof_t *proof)
{
#ifndef HB_HOST_BUILD
    return write_record(e, target_ip_be, source, result, proof, false);
#else
    /* The host build has no card to write to, and this used to answer nothing at all, which made
     * "the record could not be written" untestable off the device. It answers HB_OK for the same
     * reason the device path does: a build with no evidence store has no record to lose, and the
     * caller's refusal is for a store that exists and failed. The shape this cannot show is a
     * device whose evidence write fails, which test_console_gate.c says out loud. */
    (void)e; (void)target_ip_be; (void)source; (void)result; (void)proof;
    return HB_OK;
#endif
}

#ifdef HB_HOST_BUILD
static hb_result_t s_host_record = HB_OK;
void hb_effect_host_record_result(hb_result_t r) { s_host_record = r; }
#endif

hb_result_t hb_effect_record(hb_effect_t e, uint32_t target_ip_be, const char *source,
                             hb_result_t result, const hb_effect_proof_t *proof)
{
#ifndef HB_HOST_BUILD
    const hb_result_t rec = write_record(e, target_ip_be, source, result, proof, true);
#else
    (void)e; (void)target_ip_be; (void)source; (void)result; (void)proof;
    const hb_result_t rec = s_host_record;
#endif
    if (proof && proof->proved)
        HB_LOGI("effect", "%s: proved %s=%s", hb_gate_effect_name(e), proof->kind, proof->value);
    else
        HB_LOGI("effect", "%s: %d, unproved", hb_gate_effect_name(e), (int)result);
    return rec;
}

/* The proof the last gated run produced. The console prints the effect's own words for what it observed when the
 * body failed - `scope <file>` with a bad token used to print "failed (-8)" while the verifier's sentence sat in this
 * proof (item 9b). A copy, not a pointer into a stack frame, and it is only valid until the next run: a caller reads
 * it in the same breath as the call that wrote it, which is the only thing a surface ever does with it. */
static hb_effect_proof_t s_last_proof;
const hb_effect_proof_t *hb_effect_last_proof(void) { return &s_last_proof; }

hb_result_t hb_effect_run_gated(hb_effect_t e, uint32_t target_ip_be, hb_authority_t authority,
                                const char *source, hb_effect_body_fn body, void *ctx,
                                hb_gate_decision_t *out_decision)
{
    if (!body) return HB_ERR_ARG;
    // The gate records the decision. A refusal ends it here: nothing ran, so
    // there is no outcome to record and the record must not suggest otherwise.
    const hb_gate_decision_t d = hb_gate_check_target(e, target_ip_be, authority);
    if (out_decision) *out_decision = d;
    if (d != HB_GATE_ALLOW) return HB_ERR_PERM;

    hb_effect_proof_t proof;
    memset(&proof, 0, sizeof proof);
    const hb_result_t r = body(ctx, &proof);
    s_last_proof = proof;
    const hb_result_t rec = hb_effect_record(e, target_ip_be, source, r, &proof);
    /* A9: an effect that ran and whose record could not be written is not a success. The gate refuses what it cannot
     * record, and the run's answer has to agree with the gate it passed - otherwise the page says the effect happened,
     * the chain has no record of it, and nothing in the answer says the record is missing. A run that failed keeps its
     * own failure: the record's fate cannot turn one failure into another. */
    if (r == HB_OK && rec != HB_OK) return HB_ERR_UNRECORDED;
    return r;
}

/* hb_effect_run() was a convenience wrapper over hb_effect_run_gated() with the decision
 * out-param dropped, and nothing in the tree called it: every live path (the console, the
 * Settings screen) calls the gated form. An ungated runner that exists is a door someone
 * opens in six months for a good reason, so it is deleted rather than left on the caller
 * baseline. The only reachable path is now hb_effect_run_gated(). */
