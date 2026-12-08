// The gate's authorisation record: the free-space measurement and the record body, in a file with
// no device dependency, so a host test can reach both (Q185 face 1, Q223).
#include "hb_gate.h"
#include "hb_scope.h"
#include "hb_hal.h"
#include <stdio.h>

/* Q223: the free-space measurement on its own, so the "could not measure" branch is reachable from
 * a host test. The stub returned HB_OK in every suite, which made -1 unreachable and free_kb a
 * constant in every record the tests ever wrote. */
int32_t hb_gate_free_kb(void)
{
    /* Q185: -1 is "could not measure", never 0. Zero is the most alarming value this field can
     * carry, and "the card was full" and "the device could not read the card" must not be the same
     * number - a value that means two things means nothing. */
    uint32_t used_kb = 0, total_kb = 0;
    if (hb_hal_storage_usage(&used_kb, &total_kb) != HB_OK || total_kb <= used_kb) return -1;
    return (int32_t)(total_kb - used_kb);
}

/* Q185 face 1: the record's body, built here so its size is a compile-time fact and its values are
 * testable on the host. The format is a macro because the assert needs its length. */
#define HB_GATE_REC_FMT \
    "{\"schema\":2,\"effect\":\"%s\",\"effect_name\":\"%s\",\"decision\":\"%s\"," \
    "\"authority\":\"%s\",\"boot\":\"%s\",\"lock_set\":%s,\"free_kb\":%d," \
    "\"target\":\"%s\",\"target_desc\":\"%s\",\"token\":\"%s\"," \
    "\"operator\":\"%s\",\"scope\":\"%s\",\"case\":\"%s\",\"mode\":\"%s\"," \
    "\"clock\":\"%s\",\"time_unix\":%ld,\"monotonic_ms\":%llu,\"boot_id\":\"%08lx\"}\n"

/* The longest each substitution can be. The four scope fields are measured from the buffers they
 * come out of rather than counted by hand; the fixed strings carry the widest value their own table
 * can produce, with the table named beside each. */
#define HB_GATE_REC_VALUES_MAX ( \
    (sizeof(((hb_scope_t *)0)->token_id) - 1) + \
    (sizeof(((hb_scope_t *)0)->operator_name) - 1) + \
    (sizeof(((hb_scope_t *)0)->cidr) - 1) + \
    (sizeof(((hb_scope_t *)0)->case_id) - 1) + \
    24 +  /* effect_key: the longest in hb_gate_effect_key's table */ \
    24 +  /* effect_name: the longest in hb_gate_effect_name's table */ \
    16 +  /* decision: the longest in hb_gate_decision_name's table */ \
    20 +  /* authority: hb_gate_authority_name's longest, "management_token" */ \
    12 +  /* boot: boot_key's longest, "unverifiable" */ \
    6 +   /* lock_set: "false" */ \
    11 +  /* free_kb: -2147483648 */ \
    15 +  /* target: a dotted quad */ \
    48 +  /* target_desc: bounded descriptor, e.g. nec:addr+cmd */ \
    8 +   /* mode: hb_scope_mode_str */ \
    8 +   /* clock: hb_time_source_str */ \
    20 +  /* time_unix: a 64-bit decimal */ \
    20 +  /* monotonic_ms: a 64-bit decimal */ \
    8)    /* boot_id: %08lx */

_Static_assert(sizeof(HB_GATE_REC_FMT) - 1 + HB_GATE_REC_VALUES_MAX <= HB_GATE_REC_CAP,
               "the authorisation record cannot hold its own worst case: raise HB_GATE_REC_CAP");

size_t hb_gate_record_build(char *out, size_t cap, const hb_gate_record_fields_t *f)
{
    if (!out || cap == 0 || !f) return 0;
    const int n = snprintf(out, cap, HB_GATE_REC_FMT,
                           f->effect_key, f->effect_name, f->decision, f->authority, f->boot,
                           f->lock_set ? "true" : "false", (int)f->free_kb, f->target,
                           f->target_desc ? f->target_desc : "none",
                           f->token, f->operator_name, f->scope, f->case_id, f->mode, f->clock,
                           f->time_unix, f->monotonic_ms, f->boot_id);
    if (n <= 0 || (size_t)n >= cap) return 0;
    return (size_t)n;
}
