#include "hb_gate.h"
#include "hb_scope.h"
#include "hb_lock.h"
#include "hb_hal.h"
#include "hb_perm.h"
#include "hb_token.h"
#include "hb_time.h"
#include "hb_sys.h"
#include "hb_log.h"
#include <stdio.h>
#include <string.h>
#include <inttypes.h>
#ifndef HB_HOST_BUILD
#include "hb_evidence.h"
#include "esp_timer.h"
#endif

static uint32_t s_refusals;

/* Q199 face 3: what a record write's result says about whether the record exists. The test
 * this replaces was two exclusions - not HB_OK, not NO_HW - so HB_ERR_ALREADY_RECORDED, which
 * means a record does exist, fell into "no record": two identical actions in the same
 * millisecond made the second one REFUSED_UNRECORDED, a false refusal introduced by the fix
 * that made the write result matter at all. The groups are named rather than implied so a
 * code added tomorrow lands in UNKNOWN and is refused with a sentence that says the build
 * cannot tell, instead of being swept into a claim about the card. */
typedef enum {
    RECORD_EXISTS,    /* the record is there */
    RECORD_ABSENT,    /* it is not, and the card was asked */
    RECORD_NO_CARD,   /* there is no card: a state the product states elsewhere */
    RECORD_UNKNOWN,   /* this build does not know what the code means */
} record_state_t;

static record_state_t record_state(hb_result_t r)
{
    switch (r) {
    /* the record exists */
    case HB_OK:
    case HB_ERR_ALREADY_RECORDED:
        return RECORD_EXISTS;
    /* no card to write it on */
    case HB_ERR_NO_HW:
        return RECORD_NO_CARD;
    /* the write was attempted and there is no record */
    case HB_ERR: case HB_ERR_PERM: case HB_ERR_STATE: case HB_ERR_NOMEM: case HB_ERR_SCOPE:
    case HB_ERR_BUSY: case HB_ERR_ARG: case HB_ERR_UNRECORDED:
    case HB_ERR_MANIFEST_FORMAT: case HB_ERR_MANIFEST_TARGET: case HB_ERR_MANIFEST_SIG:
    case HB_ERR_MANIFEST_KEY: case HB_ERR_MANIFEST_DOWNGRADE: case HB_ERR_IMAGE_HASH:
    case HB_ERR_CHAIN_BROKEN: case HB_ERR_CHAIN_ORDER: case HB_ERR_CRYPTO:
    case HB_ERR_CAP_FORMAT: case HB_ERR_CAP_HASH: case HB_ERR_CAP_ROOM:
    case HB_ERR_CHAIN_UNLISTED: case HB_ERR_CHAIN_UNSIGNED: case HB_ERR_CHAIN_ROLLBACK:
        return RECORD_ABSENT;
    default:
        return RECORD_UNKNOWN;
    }
}

// The scope holds the token's fields; rebuild just enough of a token to ask the
// policy question, so the rule about which effects and which targets a token
// covers lives in one place (hb_token_covers) and not here.
static bool token_covers(hb_effect_t e, uint32_t target_ip_be)
{
    const hb_scope_t *s = hb_scope_current();
    if (!s->token_installed) return false;
    /* The token that was verified, not a partial copy of it. The copy dropped
     * monotonic_only, not_before and max_session_s, so a valid session-cap token
     * was judged as a wall-window token that expired at the epoch (Q06). */
    return hb_token_covers(&s->token, e, target_ip_be, hb_time_unix(), hb_time_clock()) == HB_TOKEN_OK;
}

#ifndef HB_HOST_BUILD
// Every decision the gate makes is an evidence record, the allowed ones too:
// "who authorised this, for what, and when" is the question a client asks after
// the job, and a chain of only refusals cannot answer it.
/* The machine key for a boot state: the record must not be keyed on a display string. */
static const char *boot_key(void)
{
    char why[96];
    switch (hb_boot_trust_state(why, sizeof why)) {
    case HB_BOOT_VERIFIED:     return "verified";
    case HB_BOOT_ABSENT:       return "absent";
    case HB_BOOT_REFUSED:      return "refused";
    case HB_BOOT_UNVERIFIABLE: return "unverifiable";
    default:                   return "unchecked";
    }
}

static hb_gate_decision_t record_decision(hb_effect_t e, hb_gate_decision_t d, uint32_t target_ip_be)
{
    const hb_scope_t *s = hb_scope_current();
    /* Q185: -1 is "could not measure", never 0. Zero is the most alarming value this field
     * can carry, and "the card was full" and "the device could not read the card" must not be
     * the same number - a value that means two things means nothing. */
    int32_t free_kb = -1;
    {
        uint32_t used_kb = 0, total_kb = 0;
        if (hb_hal_storage_usage(&used_kb, &total_kb) == HB_OK && total_kb > used_kb)
            free_kb = (int32_t)(total_kb - used_kb);
    }
    char target[16];
    target[0] = '\0';
    if (target_ip_be) {
        const uint8_t *b = (const uint8_t *)&target_ip_be;
        snprintf(target, sizeof target, "%u.%u.%u.%u", b[0], b[1], b[2], b[3]);
    }
    /* Q143: the token's case id is written into the record's body, while the directory the
     * record lands in comes from the evidence config - two sources for one fact, and nothing
     * compared them. An operator signed "this authorisation belongs to engagement X", the
     * screen said "Evidence case: CASE-0001", the record was filed under CASE-0001 and its
     * body said X, and verify never looked at the body. A mismatch is refused here: a record
     * filed under a case the token does not name is worse than no record, because it reads
     * as authorisation for work the token never covered. */
    {
        const char *ev_case = hb_evidence_case();
        if (s->case_id[0] && ev_case && ev_case[0] && strcmp(s->case_id, ev_case) != 0) {
            HB_LOGE("gate", "%s NOT recorded: the token names case %s, the evidence case is %s",
                    hb_gate_effect_key(e), s->case_id, ev_case);
            return HB_GATE_REFUSED_SCOPE;
        }
    }
    char rec[560];
    /* Q140/Q141: same shape as the effect record - a schema version, the machine key for the
     * effect with its display name beside it. */
    int n = snprintf(rec, sizeof rec,
        /* Q171: the boot trust state decides the gate's outcome and had no field in the
         * record, so a client could not tell whether the authorisation came from a device
         * running a verified image, one its manifest disowns, or one it could not check -
         * and the third is the state where everything else proceeds. Q179: whether a PIN
         * was set, because the product ships without one and the record could not say
         * whether any authentication stood in front of the device. Q180: the free space the
         * write had, so a record written on a nearly-full card does not look like one that
         * was not. All three are values this caller already holds. */
        "{\"schema\":1,\"effect\":\"%s\",\"effect_name\":\"%s\",\"decision\":\"%s\","
        "\"boot\":\"%s\",\"pin_set\":%s,\"free_kb\":%d,"
        "\"target\":\"%s\",\"token\":\"%s\","
        "\"operator\":\"%s\",\"scope\":\"%s\",\"case\":\"%s\",\"mode\":\"%s\","
        "\"clock\":\"%s\",\"time_unix\":%ld,\"monotonic_ms\":%llu,\"boot_id\":\"%08lx\"}\n",
        hb_gate_effect_key(e), hb_gate_effect_name(e), hb_gate_decision_name(d),
        boot_key(), hb_lock_is_set() ? "true" : "false", (int)free_kb, target,
        s->token_installed ? s->token_id : "none",
        s->token_installed ? s->operator_name : "none",
        s->cidr[0] ? s->cidr : "none",
        s->case_id[0] ? s->case_id : "none",
        hb_scope_mode_str(), hb_time_source_str(), (long)hb_time_unix(),
        (unsigned long long)(esp_timer_get_time() / 1000), (unsigned long)hb_boot_id());
    /* Q155: this return used to sit above the log, so an over-long record was dropped in
     * silence and the caller was handed ALLOW with nothing written. The worst case is about
     * 370 of these 560 bytes today, so it cannot fire yet - which is exactly why the drop
     * path says so out loud and returns a code no caller can read as success. */
    if (n <= 0 || (size_t)n >= sizeof rec) {
        HB_LOGE("gate", "authorisation for %s could not be built (%d bytes, room %u) - NOT recorded",
                hb_gate_effect_key(e), n, (unsigned)sizeof rec);
        return HB_GATE_REFUSED_UNRECORDED;
    }
    /* Q142: the file name is derived from the record's own digest inside
     * hb_evidence_write. This used to be authz-%05u.json from hb_evidence_count()+1 - a
     * third copy of the count, and two records written concurrently computed the same
     * name and overwrote each other. Only the stem is passed now. */
    const hb_result_t r = hb_evidence_write("authz", rec, (size_t)n, "gate", NULL, 0);
    switch (record_state(r)) {
    case RECORD_EXISTS:
        /* Includes a record that was already there for these exact bytes: the authorisation
         * does exist, and it is the same authorisation. */
        return d;
    case RECORD_NO_CARD:
        /* No card is a state the product states elsewhere; the decision stands and the
         * record is absent, which the reader of the case file can see from the card. */
        return d;
    case RECORD_ABSENT:
        HB_LOGE("gate", "authorisation record not written: %s", hb_result_name(r));
        return HB_GATE_REFUSED_UNRECORDED;
    default:
        HB_LOGE("gate", "authorisation record state not identified by this build: %s - refused",
                hb_result_name(r));
        return HB_GATE_REFUSED_UNRECORDED;
    }
}
#endif

hb_gate_decision_t hb_gate_check_target(hb_effect_t e, uint32_t target_ip_be)
{
    char why[96];
    why[0] = '\0';
    const hb_gate_inputs_t in = {
        .boot = hb_boot_trust_state(why, sizeof why),
        .scope_active = hb_scope_active(),
        .scope_confirmed = hb_scope_confirmed(),
        .token_covers = token_covers(e, target_ip_be),
        .perms = hb_perm_granted(),
    };
    hb_gate_decision_t d = hb_gate_eval(e, &in);
    if (d != HB_GATE_ALLOW) {
        s_refusals++;
        // The reason is logged, not just the verdict: a refusal nobody can
        // explain is indistinguishable from a bug.
        HB_LOGW("gate", "%s: %s%s%s", hb_gate_effect_name(e), hb_gate_decision_name(d),
                why[0] ? " - " : "", why);
    }
#ifndef HB_HOST_BUILD
    {
        const hb_gate_decision_t recorded = record_decision(e, d, target_ip_be);
        if (recorded != d) {
            /* Q193: two reasons the decision can change, and they must not share a
             * sentence - the case mismatch and a record that could not be written. */
            if (recorded == HB_GATE_REFUSED_UNRECORDED)
                HB_LOGW("gate", "%s: %s - the authorisation record could not be written",
                        hb_gate_effect_name(e), hb_gate_decision_name(recorded));
            else if (recorded == HB_GATE_REFUSED_SCOPE)
                HB_LOGW("gate", "%s: %s - the token's case does not match the evidence case",
                        hb_gate_effect_name(e), hb_gate_decision_name(recorded));
            else
                /* Q201: an exhaustive else is a guess. This one says it does not know
                 * rather than naming a cause it has not established. */
                HB_LOGW("gate", "%s: %s - cause not identified by this build",
                        hb_gate_effect_name(e), hb_gate_decision_name(recorded));
            d = recorded;
        }
    }
#endif
    return d;
}

hb_gate_decision_t hb_gate_check(hb_effect_t e) { return hb_gate_check_target(e, 0); }

uint32_t hb_gate_refusals(void) { return s_refusals; }
