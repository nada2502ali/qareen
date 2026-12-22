#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "hb_types.h"
#include "hb_gate.h"

// Running an effect, and recording what actually happened.
//
// The gate answers "may this run". That is half of an audit trail. The other half
// is what the effect did, and a return code is not that: HB_OK from a driver
// means the call was accepted, not that anything reached the world. A keypress
// that was typed and a keypress that was executed by the host look identical to
// the caller.
//
// So an effect carries a proof: an observation the effect itself produced and
// read back, in the effect's own terms. A GPIO drive reads the pin back. A
// BadUSB payload writes a nonce into a file on its own volume and reads it out
// again. An IR transmission has nothing to read back until a receiver is in the
// loop, so its proof is absent and the record says proved=false rather than
// pretending the return code was evidence.
//
// Two records per gated run, and they answer different questions:
//   hb_gate_check_target() writes "may it run, and under what token";
//   hb_effect_record()     writes "what it did, and what was observed".
// A refused run writes only the first, because nothing ran.

#define HB_EFFECT_PROOF_KIND 16
#define HB_EFFECT_PROOF_VALUE 64
/* Q222: the digest of the bytes an effect wrote, when the effect has bytes. 64 hex characters
 * plus a NUL plus slack, because a truncated digest cannot answer the question it exists for:
 * "is the file on the card the one that was sent". It is a field of its own rather than folded
 * into value, because value carries the observation in the effect's own terms and a caller that
 * has both must not have to choose which one to lose. */
#define HB_EFFECT_PROOF_DIGEST 72

typedef struct {
    bool proved;                            // the effect was observed to have happened
    char kind[HB_EFFECT_PROOF_KIND];        // "read-back", "nonce", "rx-count", ...
    char value[HB_EFFECT_PROOF_VALUE];      // the observation, as the effect reports it
    char digest[HB_EFFECT_PROOF_DIGEST];    // sha256 of the bytes written, hex, or empty
} hb_effect_proof_t;

// The body of an effect: does the work and fills in whatever proof it can.
typedef hb_result_t (*hb_effect_body_fn)(void *ctx, hb_effect_proof_t *proof);

#ifdef HB_HOST_BUILD
/* The host build has no card, so its record answers HB_OK. A suite that needs the device's failing shape sets the
 * answer here, because the branch in hb_effect_run_gated that turns a lost record into HB_ERR_UNRECORDED cannot be
 * reached on the host otherwise - and a branch nothing can reach is a branch nobody has checked. */
void hb_effect_host_record_result(hb_result_t r);
#endif

/* The fixed reasons an ungated record may give. Fixed strings rather than free prose, because they
 * go into the chain and a reader counts them: "how many actions on this device were local and
 * ungated, and for which reasons" has to be a query, not a reading exercise.
 *
 * The rule they serve: no state change without a record. An action either goes through the gate, or
 * it is recorded ungated with one of these reasons. Nothing is silent. */
#define HB_NOGATE_RAM_ONLY      "no-gate: RAM tables only, no card write to observe"
#define HB_NOGATE_LOCAL_DEVICE  "no-gate: a local act by whoever holds the device, no target, no radio"
#define HB_NOGATE_LOCAL_PRIVACY "no-gate: a local privacy setting, no target, no radio"
/* Q448 closed: recovery has no gate to ask, because the device could not verify itself - that is the state
 * the recovery console exists for. Its own reason rather than the local-device one, because "there is
 * no gate" and "the gate is not what governs this" are different facts and a reader counting them
 * wants them apart. */
#define HB_NOGATE_UNVERIFIED_BOOT "no-gate: the device could not verify itself, so there was no gate to ask"

void hb_effect_proof_set(hb_effect_proof_t *p, bool proved, const char *kind, const char *value);

/* Q448 closed: the fields a record is made of, and the one function that turns them into its body. Pure, and
 * compiled on the host as well as the device, because the record is what the chain holds and until this
 * existed no test could see a single field of it - the evidence for it was a grep over the call sites,
 * which is why a record that claimed an observation it never made could sit there looking green.
 *
 * The write is still device-only (write_record, under HB_HOST_BUILD in hb_effect.c): this is what a
 * record WOULD say. A green suite over it is not evidence about bytes on a card. */
#define HB_EFFECT_REC_CAP 768
typedef struct {
    const char *effect_key, *effect_name;
    int outcome;
    bool gated;          // the gate was asked and allowed it
    bool effect_ran;     // the call reported success
    bool observed;       // something was read back after it
    const char *proof_kind, *proof, *digest, *target, *source;
    const char *token, *operator_name, *mode, *clock;
    long time_unix;
    unsigned long long monotonic_ms;
    unsigned long boot_id;
} hb_effect_record_fields_t;

/* Q449: why a record was dropped, and how many have been. Two causes, because they are two different faults:
 * a record that does not fit the cap is a buffer to grow or a field to shorten, and a null buffer or fields is a
 * caller's mistake. The builder counts its own drops, so a drop is countable from outside this module even when
 * the caller returns early. A record that overflows is dropped rather than truncated, because half a record reads
 * as a whole one. */
typedef enum { HB_EFFECT_DROP_CAP = 0, HB_EFFECT_DROP_ARG, HB_EFFECT_DROP_COUNT } hb_effect_drop_t;
const char *hb_effect_drop_name(hb_effect_drop_t why);
uint32_t hb_effect_record_drops(hb_effect_drop_t why);
hb_result_t hb_effect_record_build(char *out, size_t cap, const hb_effect_record_fields_t *f, size_t *len);

/* How many outcome records this boot has written: the mission page's record carries it, so a reader counting
 * effects in the chain does not have to take the page's word for the number. Zero in a host build, where there is
 * no card to write to. */
uint32_t hb_effect_recorded_count(void);

/* HB_OK and *len set, HB_ERR_CAP when the record does not fit cap, HB_ERR_ARG for a null buffer or fields. */

// Gate, run, record. Returns the gate's refusal as HB_ERR_PERM without running
// the body, or the body's own result.

// The same run, also returning the gate's decision so the caller can print the
// reason it was refused. It is one gate call, not two: a caller that asked the
// gate itself and then called hb_effect_run wrote two authorisation records for
// one action, and the console is a caller that has to say why it refused.
hb_result_t hb_effect_run_gated(hb_effect_t e, uint32_t target_ip_be, hb_authority_t authority,
                                const char *source, hb_effect_body_fn body, void *ctx,
                                hb_gate_decision_t *out_decision);

/* What the last gated run's body observed, in the body's own words. For a surface that has to say why a body failed:
 * a return code is not a reason. Valid until the next run; read it in the same breath as the call. */
const hb_effect_proof_t *hb_effect_last_proof(void);

// Record an outcome for an effect whose gate was asked elsewhere (the IR front
// end gates itself at the hardware boundary). No gate call, no second decision.
// The same record for an action that did NOT pass the gate, with "gated":false. Only for
// surfaces that run when the gate cannot be asked at all (the recovery console, Q146).
//
// Q361 closed: it returns the write's result, because the caller that runs without a gate has no
// other way to keep "no record, no effect" - the gated path gets it from
// HB_GATE_REFUSED_UNRECORDED before the body runs, and a void return here made the ungated
// path "effect, then a best-effort record" instead. HB_OK means the record is on the card (or
// that this build has no card to write, which the record's reader sees from the card), and any
// other code means the caller must not act.
hb_result_t hb_effect_record_ungated(hb_effect_t e, uint32_t target_ip_be, const char *source,
                                     hb_result_t result, const hb_effect_proof_t *proof);

/* A9: the record answers now. It was void, so an effect that ran and whose record could not be written reported
 * success - the one thing the gate refuses to do, since the gate refuses what it cannot record. The return is the
 * store's answer, and hb_effect_run_gated() turns a lost record into HB_ERR_UNRECORDED. A caller whose own result is
 * already a failure keeps that failure: the record's fate does not turn a failed run into a different failure. */
hb_result_t hb_effect_record(hb_effect_t e, uint32_t target_ip_be, const char *source,
                      hb_result_t result, const hb_effect_proof_t *proof);
