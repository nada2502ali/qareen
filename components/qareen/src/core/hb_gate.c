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
    case HB_ERR_BUSY: case HB_ERR_ARG: case HB_ERR_UNRECORDED: case HB_ERR_CARD_READ:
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

static const char *boot_key(hb_boot_state_t b)
{
    switch (b) {
    case HB_BOOT_VERIFIED:     return "verified";
    case HB_BOOT_ABSENT:       return "absent";
    case HB_BOOT_REFUSED:      return "refused";
    case HB_BOOT_UNVERIFIABLE: return "unverifiable";
    default:                   return "unchecked";
    }
}

/* Q449/queue item 3: the mapping that decides what the record says, host-compiled. It sat inside the device-only
 * block, so a host test could prove the builder formats what it is handed and nothing compiled the code that decides
 * what it is handed - a claim about the record's honesty was a claim about a block no host test builds. */
hb_gate_record_fields_t hb_gate_record_fields_from(hb_effect_t e, hb_gate_decision_t d, const char *target,
                                                   hb_boot_state_t boot, hb_authority_t authority,
                                                   const hb_gate_env_t *env)
{
    const hb_gate_env_t none = {0};
    if (!env) env = &none;
    const hb_gate_record_fields_t f = {
        .effect_key = hb_gate_effect_key(e),
        .effect_name = hb_gate_effect_name(e),
        .decision = hb_gate_decision_name(d),
        .authority = hb_gate_authority_name(authority),
        .boot = boot_key(boot),
        .lock_set = env->lock_set,
        .free_kb = env->free_kb,
        .target = target ? target : "",
        .token = env->token ? env->token : "none",
        .operator_name = env->operator_name ? env->operator_name : "none",
        .scope = env->scope ? env->scope : "none",
        .case_id = env->case_id ? env->case_id : "none",
        .mode = env->mode ? env->mode : "none",
        .clock = env->clock ? env->clock : "none",
        .time_unix = env->time_unix,
        .monotonic_ms = env->monotonic_ms,
        .boot_id = env->boot_id,
    };
    return f;
}

#ifndef HB_HOST_BUILD
// Every decision the gate makes is an evidence record, the allowed ones too:
// "who authorised this, for what, and when" is the question a client asks after
// the job, and a chain of only refusals cannot answer it.
/* The machine key for a boot state: the record must not be keyed on a display string. */
/* Q185 closed face 3: this used to read the boot state a second time, so the record and the decision
 * could disagree if the check ran between them. It now takes the state the decision was made on. */

static hb_gate_decision_t record_decision(hb_effect_t e, hb_gate_decision_t d, uint32_t target_ip_be,
                                          hb_boot_state_t boot, hb_authority_t authority)
{
    const hb_scope_t *s = hb_scope_current();
    /* Q185 closed: -1 is "could not measure", never 0. Zero is the most alarming value this field
     * can carry, and "the card was full" and "the device could not read the card" must not be
     * the same number - a value that means two things means nothing. */
    const int32_t free_kb = hb_gate_free_kb();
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
    char rec[HB_GATE_REC_CAP];
    /* Q140/Q141: same shape as the effect record - a schema version, the machine key for the
     * effect with its display name beside it. Q171/Q179/Q180: the boot trust state, whether a lock
     * is set, and the free space the write had are all fields, because a record that omits them
     * cannot answer whether the authorisation came from a device it could verify, from one with no
     * authentication in front of it, or on a card about to fill. Q310: the lock field says a PIN
     * value exists, not that one was asked for - it is `lock_set`, not `pin_set`. */
    const hb_gate_env_t env = {
        .lock_set = hb_lock_is_set(),
        .free_kb = free_kb,
        .token = s->token_installed ? s->token_id : "none",
        .operator_name = s->token_installed ? s->operator_name : "none",
        .scope = s->cidr[0] ? s->cidr : "none",
        .case_id = s->case_id[0] ? s->case_id : "none",
        .mode = hb_scope_mode_str(),
        .clock = hb_time_source_str(),
        .time_unix = (long)hb_time_unix(),
        .monotonic_ms = (unsigned long long)(esp_timer_get_time() / 1000),
        .boot_id = (unsigned long)hb_boot_id(),
    };
    const hb_gate_record_fields_t f = hb_gate_record_fields_from(e, d, target, boot, authority, &env);
    const size_t n = hb_gate_record_build(rec, sizeof rec, &f);
    /* Q155: this return used to sit above the log, so an over-long record was dropped in
     * silence and the caller was handed ALLOW with nothing written. Q185 closed: the worst case used to
     * be a sentence here - "about 370 of these 560 bytes" - and it was wrong through two changes
     * to the record. The static assert above proves the buffer holds the worst case now, so this
     * is a guard against a future field rather than a claim about today, and it still returns a
     * code no caller can read as success. */
    if (n == 0) {
        HB_LOGE("gate", "authorisation for %s could not be built (room %u) - NOT recorded",
                hb_gate_effect_key(e), (unsigned)sizeof rec);
        return HB_GATE_REFUSED_UNRECORDED;
    }
    /* Q142: the file name is derived from the record's own digest inside
     * hb_evidence_write. This used to be authz-%05u.json from hb_evidence_count()+1 - a
     * third copy of the count, and two records written concurrently computed the same
     * name and overwrote each other. Only the stem is passed now. */
    const hb_result_t r = hb_evidence_write("authz", rec, n, "gate", NULL, 0);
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

hb_gate_decision_t hb_gate_check_target(hb_effect_t e, uint32_t target_ip_be,
                                       hb_authority_t authority)
{
    char why[96];
    why[0] = '\0';
    const hb_gate_inputs_t in = {
        .boot = hb_boot_trust_state(why, sizeof why),
        .scope_active = hb_scope_active(),
        .scope_confirmed = hb_scope_confirmed(),
        .token_covers = token_covers(e, target_ip_be),
        /* Q417: the target the caller named, so the decision can tell "this effect has no target" from
         * "this effect needs one and the caller gave none". */
        .target_named = (target_ip_be != 0),
        .perms = hb_perm_granted(),
        .authority = authority,
        /* Q586 closed: the presence the gate compares the offered authority against, read from the device rather than
         * from the caller. A caller cannot set this. */
        .presence = hb_lock_presence_proved(HB_LOCK_PRESENCE_WINDOW_MS),
    };
    hb_gate_decision_t d = hb_gate_eval(e, &in);
#ifdef HB_HOST_BUILD
    /* Q766/Q768 probe: the four facts that say whether the gate is being asked the question we think it is. Host only,
     * and temporary - it comes out when the row closes. */
    fprintf(stderr, "gateprobe|effect=%s|boot=%d|%s:%d|verdict=%s\n",
            hb_gate_effect_name(e), (int)in.boot, __FILE__, __LINE__, hb_gate_decision_name(d));
#endif
    if (d != HB_GATE_ALLOW) {
        // The reason is logged, not just the verdict: a refusal nobody can
        // explain is indistinguishable from a bug.
        HB_LOGW("gate", "%s: %s%s%s", hb_gate_effect_name(e), hb_gate_decision_name(d),
                why[0] ? " - " : "", why);
    }
#ifndef HB_HOST_BUILD
    {
        const hb_gate_decision_t recorded = record_decision(e, d, target_ip_be, in.boot, in.authority);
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
                /* An exhaustive else is a guess. This one says it does not know
                 * rather than naming a cause it has not established. */
                HB_LOGW("gate", "%s: %s - cause not identified by this build",
                        hb_gate_effect_name(e), hb_gate_decision_name(recorded));
            d = recorded;
        }
    }
#endif
    /* Q558: counted once, here, after the record path has had its say. The counter used to be incremented on the
     * decision from hb_gate_eval(), before record_decision() could turn an allow into REFUSED_UNRECORDED or
     * REFUSED_SCOPE - so the number the mission page prints could be lower than the number of actions refused, and low
     * for exactly the class that matters: refused because the authorisation could not be written. */
    if (d != HB_GATE_ALLOW) s_refusals++;
    return d;
}

hb_gate_decision_t hb_gate_check(hb_effect_t e, hb_authority_t authority)
{
    return hb_gate_check_target(e, 0, authority);
}

uint32_t hb_gate_refusals(void) { return s_refusals; }
