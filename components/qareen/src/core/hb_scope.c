#include "hb_scope.h"
#include "hb_utf8.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "esp_timer.h"
#include "hb_log.h"
#include "hb_event.h"
#include "hb_token.h"
#include "hb_crypto.h"
#include "hb_time.h"
#include "hb_evidence.h"

static hb_scope_t s_scope;
static uint32_t s_denied;
static uint32_t s_seq;
static char s_last_refusal[64];

void hb_scope_init(void)
{
    memset(&s_scope, 0, sizeof(s_scope));
    s_denied = 0;
    s_seq = 0;
    s_last_refusal[0] = '\0';
}

hb_result_t hb_scope_parse_cidr(const char *cidr, uint32_t *net_be, uint32_t *mask_be)
{
    // One parser, in the module that has to police a /0 on its own.
    return hb_token_parse_cidr(cidr, net_be, mask_be);
}

/* Q321 closed/Q532 closed, D136: a scope transition is a record of its own, not an effect. The scope is the authorisation every
 * later record is attributed to, so the trail has to say when one opened, when a token authorised it, and when it
 * ended - and the record is written on the transition, never on the call: hb_scope_active() runs on every gate check,
 * and a thousand reads with no transition must add nothing. The record carries the state before and the state after,
 * which is the pair the checker holds; it names no operator-supplied text, because a name is user data and this
 * record is not escaped. */
static void scope_record(const char *event, const char *origin, const char *before, const char *after)
{
    char rec[192];
    const int n = snprintf(rec, sizeof rec,
                           "{\"event\":\"%s\",\"origin\":\"%s\",\"before\":\"%s\",\"after\":\"%s\","
                           "\"assessment\":\"%s\"}",
                           event, origin, before, after, s_scope.id);
    if (n <= 0 || (size_t)n >= sizeof rec) { HB_LOGW("scope", "transition record too long"); return; }
    const hb_result_t r = hb_evidence_write("scope", rec, (size_t)n, "scope", NULL, 0);
    if (r != HB_OK) HB_LOGW("scope", "transition record refused (%d)", (int)r);
}

hb_result_t hb_scope_begin(const char *origin, const char *name, const char *cidr, uint32_t minutes)
{
    uint32_t net, mask;
    if (hb_scope_parse_cidr(cidr, &net, &mask) != HB_OK) return HB_ERR_ARG;
    if (mask == 0) return HB_ERR_ARG;   // a /0 is never an authorised scope
    memset(&s_scope, 0, sizeof(s_scope));
    snprintf(s_scope.id, sizeof(s_scope.id), "ASM-%04u", (unsigned)(++s_seq));
    snprintf(s_scope.name, sizeof(s_scope.name), "%s", name ? name : "assessment");
    snprintf(s_scope.cidr, sizeof(s_scope.cidr), "%s", cidr);
    s_scope.net_be = net;
    s_scope.mask_be = mask;
    s_scope.started_ms = (uint64_t)(esp_timer_get_time() / 1000);
    s_scope.expires_ms = s_scope.started_ms + (uint64_t)minutes * 60000ull;
    s_scope.active = true;
    s_scope.token_installed = false;
    HB_LOGI("scope", "%s requested, target %s, %u min, awaiting a signed token", s_scope.id, cidr,
            (unsigned)minutes);
    hb_event_publish_simple(HB_EV_SCOPE_CHANGED, 1, 0);
    scope_record("open", origin && origin[0] ? origin : "unspecified", "none", "requested");
    return HB_OK;
}

// The device's verifier: the same ECDSA P-256 check the manifest uses, behind the
// token module's three-valued answer.
static hb_token_sig_t dev_verify(const uint8_t *msg, size_t len, const uint8_t *sig,
                                 size_t siglen, uint32_t key_id)
{
    const hb_result_t r = hb_crypto_verify_msg(msg, len, sig, siglen, key_id);
    if (r == HB_OK) return HB_TOKEN_SIG_OK;
    if (r == HB_ERR_MANIFEST_KEY) return HB_TOKEN_SIG_KEY_UNKNOWN;
    return HB_TOKEN_SIG_BAD;
}

// The one door to a confirmed scope. Everything the gate later relies on is
// decided here, on bytes the device verified itself: who signed, which target,
// which effects, and until when.
hb_result_t hb_scope_install_token(const uint8_t *blob, size_t len)
{
    const hb_clock_t clk = hb_time_clock();
    const int64_t now = hb_time_unix();
    hb_token_t t;
    const hb_token_status_t st = hb_token_verify(blob, len, dev_verify, now, clk, &t);
    if (st != HB_TOKEN_OK) {
        snprintf(s_last_refusal, sizeof s_last_refusal, "%.63s", hb_token_status_name(st));
        HB_LOGW("scope", "token refused: %s", s_last_refusal);
        hb_event_publish_simple(HB_EV_SCOPE_CHANGED, 3, 0);
        return HB_ERR_ARG;
    }
    const uint64_t now_ms = (uint64_t)(esp_timer_get_time() / 1000);
    /* hb_token_verify bounds the remaining lifetime at HB_TOKEN_MAX_WINDOW_S, and this clamps anyway:
     * a bound enforced in one place is a bound someone routes around, and expires_ms = now_ms + span_ms
     * must not wrap. The subtraction is written so it cannot overflow whatever the signer sends - a
     * not_after at or before now contributes no span rather than a negative one cast to uint64. */
    const int64_t span_s = t.not_after > now ? t.not_after - now : 0;
    uint64_t span_ms = t.max_session_s
        ? (uint64_t)t.max_session_s * 1000ull
        : (uint64_t)span_s * 1000ull;
    if (span_ms > (uint64_t)HB_TOKEN_MAX_WINDOW_S * 1000ull) span_ms = (uint64_t)HB_TOKEN_MAX_WINDOW_S * 1000ull;

    /* Q218 closed: this used to assign a second id, so a scope requested as ASM-0001 was authorised as
     * ASM-0002: the log read "ASM-0001 requested" and "ASM-0002 authorised", the mission screen
     * showed ASM-0002, and every record written in between carried ASM-0001 with token:none. The id
     * is the only handle tying screen, log and record to one assessment, and it moved at the moment
     * the assessment became real. Assigned once, in hb_scope_begin. */
    char keep_id[sizeof s_scope.id];
    snprintf(keep_id, sizeof keep_id, "%s", s_scope.id);
    memset(&s_scope, 0, sizeof(s_scope));
    if (keep_id[0]) snprintf(s_scope.id, sizeof(s_scope.id), "%s", keep_id);
    else snprintf(s_scope.id, sizeof s_scope.id, "ASM-%04u", (unsigned)(++s_seq));
    /* These are stored fields cut to a width, and the width is in bytes: an operator name is user data, so a
     * cut can land inside a character and leave a name that is not text any more. Each keeps its head - the
     * distinguishing part of a scope, a case id and a cidr is at the front, and a tail cut would turn two
     * different cases into the same label. */
    snprintf(s_scope.name, sizeof(s_scope.name), "%.*s",
             (int)hb_utf8_prefix(t.scope_name, sizeof(s_scope.name) - 1), t.scope_name);
    snprintf(s_scope.cidr, sizeof(s_scope.cidr), "%.*s",
             (int)hb_utf8_prefix(t.cidr, sizeof(s_scope.cidr) - 1), t.cidr);
    s_scope.net_be = t.net_be;
    s_scope.mask_be = t.mask_be;
    s_scope.started_ms = now_ms;
    s_scope.expires_ms = now_ms + span_ms;
    s_scope.active = true;
    s_scope.token_installed = true;
    hb_token_id_hex(&t, s_scope.token_id);
    snprintf(s_scope.operator_name, sizeof(s_scope.operator_name), "%.*s",
             (int)hb_utf8_prefix(t.operator_name, sizeof(s_scope.operator_name) - 1), t.operator_name);
    snprintf(s_scope.case_id, sizeof(s_scope.case_id), "%.*s",
             (int)hb_utf8_prefix(t.case_id, sizeof(s_scope.case_id) - 1), t.case_id);
    s_scope.token_effects = t.effects;
    s_scope.monotonic_only = t.monotonic_only;
    s_scope.max_session_s = t.max_session_s;
    s_scope.token_not_after = t.not_after;
    s_scope.token_install_ms = now_ms;
    s_scope.token = t;
    s_last_refusal[0] = '\0';
    HB_LOGI("scope", "%s authorised by token %s, operator %s, target %s, effects 0x%08x, %s",
            s_scope.id, s_scope.token_id, s_scope.operator_name, s_scope.cidr,
            (unsigned)s_scope.token_effects, hb_token_mode_name(t.monotonic_only));
    hb_event_publish_simple(HB_EV_SCOPE_CHANGED, 2, 0);
    scope_record("install", "token", "requested", "authorised");
    return HB_OK;
}

bool hb_scope_hex_append(const char *hex, uint8_t *buf, size_t *len, size_t cap)
{
    if (!hex || !buf || !len) return false;
    size_t n = *len;
    int hi = -1;
    for (const char *p = hex; *p; p++) {
        const char c = *p;
        int v;
        if (c >= '0' && c <= '9') v = c - '0';
        else if (c >= 'a' && c <= 'f') v = c - 'a' + 10;
        else if (c >= 'A' && c <= 'F') v = c - 'A' + 10;
        else if (c == ' ' || c == '\t') continue;
        else return false;
        if (hi < 0) { hi = v; continue; }
        if (n >= cap) return false;
        buf[n++] = (uint8_t)((hi << 4) | v);
        hi = -1;
    }
    if (hi >= 0) return false;   /* an odd digit count is half a byte, not a byte */
    *len = n;
    return true;
}

hb_result_t hb_scope_install_token_file(const char *path)
{
    if (!path) return HB_ERR_ARG;
    FILE *f = fopen(path, "rb");
    if (!f) {
        snprintf(s_last_refusal, sizeof s_last_refusal, "no token file at that path");
        HB_LOGW("scope", "token file not found: %s", path);
        return HB_ERR_NO_HW;
    }
    uint8_t buf[HB_TOKEN_MAX_LEN + 1];
    const size_t got = fread(buf, 1, sizeof buf, f);
    fclose(f);
    return hb_scope_install_token(buf, got);
}

void hb_scope_end(void)
{
    if (!s_scope.active && !s_scope.token_installed) return;
    scope_record("end", "operator", s_scope.token_installed ? "authorised" : "requested", "none");
    HB_LOGI("scope", "%s closed", s_scope.id);
    memset(&s_scope, 0, sizeof(s_scope));
    /* The confirmation a gated app needs was given for this scope, and it goes with it - but the disarm is called by
     * the operator's own path (hb_scope_end's callers), not from here: this module is linked by six suites that have no
     * app registry, and a scope module that reaches into hb_app.c is a dependency those suites did not ask for. */
    hb_event_publish_simple(HB_EV_SCOPE_CHANGED, 0, 0);
}

bool hb_scope_active(void)
{
    if (!s_scope.active) return false;
    uint64_t now = (uint64_t)(esp_timer_get_time() / 1000);
    if (now > s_scope.expires_ms) {
        scope_record("end", "expiry", s_scope.token_installed ? "authorised" : "requested", "none");
        HB_LOGW("scope", "%s expired", s_scope.id);
        s_scope.active = false;
        return false;
    }
    return true;
}

// Re-checked on every gate call, not once at install: a token that runs out
// while the operator is mid-action stops unlocking that action.
bool hb_scope_token_valid(void)
{
    if (!s_scope.token_installed) return false;
    const uint64_t now_ms = (uint64_t)(esp_timer_get_time() / 1000);
    if (s_scope.max_session_s) {
        const uint64_t cap = (uint64_t)s_scope.max_session_s * 1000ull;
        if (now_ms > s_scope.token_install_ms && now_ms - s_scope.token_install_ms > cap) return false;
    }
    // The mode decides which bound is checked, and a wall-window token is never
    // checked against the cap instead of the window: a device that lost its clock
    // after install stops honouring a wall token, it does not quietly continue on
    // the cap.
    /* Only the wall-window mode needs a clock, and the unset check used to sit
     * above the branch, so a session-cap token - the mode the header says runs
     * without a clock - was refused before its own rule was read (Q06). */
    if (!s_scope.monotonic_only) {
        const hb_clock_t clk = hb_time_clock();
        if (clk != HB_CLOCK_SNTP) return false;
        const int64_t now = hb_time_unix();
        if (now < 0 || now > s_scope.token_not_after) return false;
    }
    return true;
}

bool hb_scope_confirmed(void)
{
    return hb_scope_active() && s_scope.token_installed && hb_scope_token_valid();
}

uint32_t hb_scope_token_effects(void) { return s_scope.token_installed ? s_scope.token_effects : 0; }
const char *hb_scope_last_refusal(void) { return s_last_refusal; }

/* Q213 closed: the terminal printed hb_scope_mode_str() under the label "expiry", so an operator asking when
 * their authority ends was shown "expiry session cap" - a line shaped like an answer that contains no
 * time, which is why nobody looks at it twice. Both are shown now: the bound says what kind of limit
 * it is and whether the instant can be trusted, and expires is the instant or the span. Returns the
 * number of bytes the line wants, the way snprintf does, so a caller can tell truncation from a full
 * line. */
/* Q226 closed: the last 59 seconds before the end and the first minute after it both printed "0 min from
 * now" - the line said about to end at the one moment it had ended, and the gate was refusing. Three
 * states, and the word expired is in the third, because "about to end" and "has ended" are not the
 * same sentence to a person holding the device. */
static void span_phrase(char *out, size_t n, uint64_t end_ms, uint64_t now_ms)
{
    if (end_ms <= now_ms) {
        const unsigned long ago = (unsigned long)((now_ms - end_ms) / 1000ull);
        if (ago < 60) snprintf(out, n, "expired less than a minute ago");
        else snprintf(out, n, "expired %lu min ago", ago / 60ul);
    } else {
        const unsigned long left = (unsigned long)((end_ms - now_ms) / 1000ull);
        if (left < 60) snprintf(out, n, "less than a minute from now");
        else snprintf(out, n, "%lu min from now", left / 60ul);
    }
}

size_t hb_scope_bound_line(char *out, size_t n)
{
    if (!out || !n) return 0;
    out[0] = 0;
    const uint64_t now_ms = (uint64_t)(esp_timer_get_time() / 1000);
    /* Q226 closed: a display reading a cache of a fact it can compute is how the expired state became
     * reachable at all. This asks the scope itself first, so the line describes the device now. */
    if (!hb_scope_active()) {
        /* And "nothing is active" covered two different facts: never had a scope, and had one that has
         * ended. The second is the one a person needs to see, because the gate is refusing. */
        if (s_scope.id[0] && s_scope.expires_ms && now_ms > s_scope.expires_ms) {
            char span[64];
            span_phrase(span, sizeof span, s_scope.expires_ms, now_ms);
            return (size_t)snprintf(out, n, "bound none (the scope %s has ended)\nexpires %s\n",
                                    s_scope.id, span);
        }
        return (size_t)snprintf(out, n, "bound none\nexpires nothing is active\n");
    }
    if (!s_scope.token_installed) {
        char span[64];
        span_phrase(span, sizeof span, s_scope.expires_ms, now_ms);
        return (size_t)snprintf(out, n,
            "bound none (no token installed, so nothing is authorised)\n"
            "expires %s (the requested session length)\n", span);
    }
    const char *mode = hb_scope_mode_str();
    if (s_scope.monotonic_only || s_scope.max_session_s) {
        const uint64_t end = s_scope.max_session_s
            ? s_scope.token_install_ms + (uint64_t)s_scope.max_session_s * 1000ull
            : s_scope.expires_ms;
        char span[64];
        span_phrase(span, sizeof span, end, now_ms);
        return (size_t)snprintf(out, n,
            "bound %s (a session cap: counted from the moment the token was installed)\n"
            "expires %s\n", mode, span);
    }
    if (s_scope.token_not_after > 0) {
        if (hb_time_clock() == HB_CLOCK_UNSET) {
            return (size_t)snprintf(out, n,
                "bound %s (a wall window, but this device has no disciplined clock)\n"
                "expires unix %lld, which this device cannot turn into a time\n",
                mode, (long long)s_scope.token_not_after);
        }
        return (size_t)snprintf(out, n,
            "bound %s (a wall window)\nexpires unix %lld\n", mode, (long long)s_scope.token_not_after);
    }
    return (size_t)snprintf(out, n, "bound %s\nexpires not stated by the token\n", mode);
}

/* Q213 closed, second call site: the mission screen drew hb_scope_mode_str() in a row labelled "Expiry",
 * the same defect as the terminal's. One value, from the same facts as the two-line block, so the
 * two screens cannot disagree about when the authority ends. */
size_t hb_scope_expiry_value(char *out, size_t n)
{
    if (!out || !n) return 0;
    out[0] = 0;
    const uint64_t now_ms = (uint64_t)(esp_timer_get_time() / 1000);
    if (!hb_scope_active()) {
        if (s_scope.id[0] && s_scope.expires_ms && now_ms > s_scope.expires_ms) {
            char span[64];
            span_phrase(span, sizeof span, s_scope.expires_ms, now_ms);
            return (size_t)snprintf(out, n, "%s", span);
        }
        return (size_t)snprintf(out, n, "nothing is active");
    }
    if (!s_scope.token_installed) {
        char span[64];
        span_phrase(span, sizeof span, s_scope.expires_ms, now_ms);
        return (size_t)snprintf(out, n, "%s (no token)", span);
    }
    if (s_scope.monotonic_only || s_scope.max_session_s) {
        const uint64_t end = s_scope.max_session_s
            ? s_scope.token_install_ms + (uint64_t)s_scope.max_session_s * 1000ull
            : s_scope.expires_ms;
        char span[64];
        span_phrase(span, sizeof span, end, now_ms);
        return (size_t)snprintf(out, n, "%s", span);
    }
    if (s_scope.token_not_after > 0) {
        return (size_t)snprintf(out, n, hb_time_clock() == HB_CLOCK_UNSET
                                ? "unix %lld (no clock)" : "unix %lld",
                                (long long)s_scope.token_not_after);
    }
    return (size_t)snprintf(out, n, "not stated by the token");
}

const char *hb_scope_mode_str(void)
{
    return s_scope.token_installed ? hb_token_mode_name(s_scope.monotonic_only) : "none";
}

bool hb_scope_contains(const uint8_t ip[4])
{
    if (!ip) return false;
    uint32_t ip_be;
    memcpy(&ip_be, ip, sizeof ip_be);
    if (!hb_scope_confirmed()) return false;
    return (ip_be & s_scope.mask_be) == s_scope.net_be;
}

bool hb_scope_allows(const uint8_t ip[4])
{
    if (!ip) return false;
    /* The token's net_be and mask_be are the host value of the wire bytes
     * (hb_token_parse_cidr memcpy's them), so the target is converted the same
     * way here and nowhere else. Passing a host-order integer was the defect:
     * app_recon sent 0xC0A8010A against a scope holding 0x0001A8C0 and every
     * candidate read "refused" (Q07). */
    uint32_t ip_be;
    memcpy(&ip_be, ip, sizeof ip_be);
    if (!hb_scope_confirmed()) return false;
    if ((ip_be & s_scope.mask_be) != s_scope.net_be) { s_denied++; return false; }
    return true;
}

uint32_t hb_scope_denied(void) { return s_denied; }
const hb_scope_t *hb_scope_current(void) { return &s_scope; }
