#include "hb_scope.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "esp_timer.h"
#include "hb_log.h"
#include "hb_event.h"
#include "hb_token.h"
#include "hb_crypto.h"
#include "hb_time.h"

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

hb_result_t hb_scope_begin(const char *name, const char *cidr, uint32_t minutes)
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
    const uint64_t span_ms = t.max_session_s
        ? (uint64_t)t.max_session_s * 1000ull
        : (uint64_t)(t.not_after - now) * 1000ull;

    /* Q218: this used to assign a second id, so a scope requested as ASM-0001 was authorised as
     * ASM-0002: the log read "ASM-0001 requested" and "ASM-0002 authorised", the mission screen
     * showed ASM-0002, and every record written in between carried ASM-0001 with token:none. The id
     * is the only handle tying screen, log and record to one assessment, and it moved at the moment
     * the assessment became real. Assigned once, in hb_scope_begin. */
    char keep_id[sizeof s_scope.id];
    snprintf(keep_id, sizeof keep_id, "%s", s_scope.id);
    memset(&s_scope, 0, sizeof(s_scope));
    if (keep_id[0]) snprintf(s_scope.id, sizeof(s_scope.id), "%s", keep_id);
    else snprintf(s_scope.id, sizeof s_scope.id, "ASM-%04u", (unsigned)(++s_seq));
    snprintf(s_scope.name, sizeof(s_scope.name), "%.31s", t.scope_name);
    snprintf(s_scope.cidr, sizeof(s_scope.cidr), "%.19s", t.cidr);
    s_scope.net_be = t.net_be;
    s_scope.mask_be = t.mask_be;
    s_scope.started_ms = now_ms;
    s_scope.expires_ms = now_ms + span_ms;
    s_scope.active = true;
    s_scope.token_installed = true;
    hb_token_id_hex(&t, s_scope.token_id);
    snprintf(s_scope.operator_name, sizeof(s_scope.operator_name), "%.24s", t.operator_name);
    snprintf(s_scope.case_id, sizeof(s_scope.case_id), "%.16s", t.case_id);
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
    return HB_OK;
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
    HB_LOGI("scope", "%s closed", s_scope.id);
    memset(&s_scope, 0, sizeof(s_scope));
    hb_event_publish_simple(HB_EV_SCOPE_CHANGED, 0, 0);
}

bool hb_scope_active(void)
{
    if (!s_scope.active) return false;
    uint64_t now = (uint64_t)(esp_timer_get_time() / 1000);
    if (now > s_scope.expires_ms) {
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

/* Q213: the terminal printed hb_scope_mode_str() under the label "expiry", so an operator asking when
 * their authority ends was shown "expiry session cap" - a line shaped like an answer that contains no
 * time, which is why nobody looks at it twice. Both are shown now: the bound says what kind of limit
 * it is and whether the instant can be trusted, and expires is the instant or the span. Returns the
 * number of bytes the line wants, the way snprintf does, so a caller can tell truncation from a full
 * line. */
size_t hb_scope_bound_line(char *out, size_t n)
{
    if (!out || !n) return 0;
    out[0] = 0;
    if (!s_scope.active) {
        return (size_t)snprintf(out, n, "bound none\nexpires nothing is active\n");
    }
    const uint64_t now_ms = (uint64_t)(esp_timer_get_time() / 1000);
    if (!s_scope.token_installed) {
        const unsigned long left_s = s_scope.expires_ms > now_ms
            ? (unsigned long)((s_scope.expires_ms - now_ms) / 1000ull) : 0;
        return (size_t)snprintf(out, n,
            "bound none (no token installed, so nothing is authorised)\n"
            "expires %lu min from now (the requested session length)\n", left_s / 60ul);
    }
    const char *mode = hb_scope_mode_str();
    if (s_scope.monotonic_only || s_scope.max_session_s) {
        const uint64_t end = s_scope.max_session_s
            ? s_scope.token_install_ms + (uint64_t)s_scope.max_session_s * 1000ull
            : s_scope.expires_ms;
        const unsigned long left_s = end > now_ms ? (unsigned long)((end - now_ms) / 1000ull) : 0;
        return (size_t)snprintf(out, n,
            "bound %s (a session cap: counted from the moment the token was installed)\n"
            "expires %lu min from now\n", mode, left_s / 60ul);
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

/* Q213, second call site: the mission screen drew hb_scope_mode_str() in a row labelled "Expiry",
 * the same defect as the terminal's. One value, from the same facts as the two-line block, so the
 * two screens cannot disagree about when the authority ends. */
size_t hb_scope_expiry_value(char *out, size_t n)
{
    if (!out || !n) return 0;
    out[0] = 0;
    if (!s_scope.active) return (size_t)snprintf(out, n, "nothing is active");
    const uint64_t now_ms = (uint64_t)(esp_timer_get_time() / 1000);
    if (!s_scope.token_installed) {
        const unsigned long left_s = s_scope.expires_ms > now_ms
            ? (unsigned long)((s_scope.expires_ms - now_ms) / 1000ull) : 0;
        return (size_t)snprintf(out, n, "%lu min (no token)", left_s / 60ul);
    }
    if (s_scope.monotonic_only || s_scope.max_session_s) {
        const uint64_t end = s_scope.max_session_s
            ? s_scope.token_install_ms + (uint64_t)s_scope.max_session_s * 1000ull
            : s_scope.expires_ms;
        const unsigned long left_s = end > now_ms ? (unsigned long)((end - now_ms) / 1000ull) : 0;
        return (size_t)snprintf(out, n, "%lu min left", left_s / 60ul);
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
