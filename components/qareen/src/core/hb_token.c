#include "hb_token.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *hb_token_status_name(hb_token_status_t s)
{
    switch (s) {
    case HB_TOKEN_OK:           return "authorised";
    case HB_TOKEN_ERR_FORMAT:   return "not a token";
    case HB_TOKEN_ERR_KEY:      return "signed by a key this device does not hold";
    case HB_TOKEN_ERR_SIG:      return "signature does not verify";
    case HB_TOKEN_ERR_CLOCK:    return "no trusted clock, so an expiry cannot be checked";
    case HB_TOKEN_ERR_NOT_YET:  return "not valid yet";
    case HB_TOKEN_ERR_EXPIRED:  return "expired";
    case HB_TOKEN_ERR_SCOPE:    return "scope refused";
    case HB_TOKEN_ERR_EFFECT:   return "this token does not cover that action";
    case HB_TOKEN_ERR_TARGET:   return "target outside the scope this token names";
    default:                    return "refused";
    }
}

const char *hb_token_mode_name(bool monotonic_only)
{
    return monotonic_only ? "session cap" : "wall window";
}

static uint16_t rd16(const uint8_t *p) { return (uint16_t)(p[0] | ((uint16_t)p[1] << 8)); }
static uint32_t rd32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static uint64_t rd64(const uint8_t *p)
{
    return (uint64_t)rd32(p) | ((uint64_t)rd32(p + 4) << 32);
}

// A text field is NUL padded and must carry at least one printable byte. Reading
// stops at the first NUL, so a field without one is not a field.
static bool copy_field(const uint8_t *src, size_t n, char *dst, size_t dn)
{
    size_t i = 0;
    while (i < n && src[i]) {
        /* Q409 closed: a control byte was refused and the two characters that end a JSON string were not. Every
         * field copied here is interpolated into an authorisation record with %s, so a token carrying a
         * quote closed the string early and a backslash started an escape: the record then said something
         * the gate never decided, in a file whose whole purpose is to be read as the device's account of
         * what it authorised. Neither character has a legitimate use in a scope id, an operator name or a
         * CIDR, so the field is refused rather than escaped - an escape is a second grammar to get right,
         * and the signer controls what it puts in a field. */
        if (src[i] < 0x20 || src[i] == 0x7f || src[i] == '"' || src[i] == '\\') return false;
        if (i + 1 >= dn) return false;
        dst[i] = (char)src[i];
        i++;
    }
    dst[i] = '\0';
    return i > 0;
}

hb_token_status_t hb_token_verify(const uint8_t *blob, size_t len,
                                  hb_token_verify_fn vf,
                                  int64_t now_unix, hb_clock_t clock,
                                  hb_token_t *out)
{
    if (!blob || len < HB_TOKEN_HDR_LEN + 2 || len > HB_TOKEN_MAX_LEN) return HB_TOKEN_ERR_FORMAT;
    if (memcmp(blob, HB_TOKEN_MAGIC, 4) != 0) return HB_TOKEN_ERR_FORMAT;
    if (blob[4] != HB_TOKEN_VERSION) return HB_TOKEN_ERR_FORMAT;
    if (blob[5] & ~HB_TOKEN_FLAG_MONOTONIC_ONLY) return HB_TOKEN_ERR_FORMAT;  // unknown flag: refuse
    if (rd16(blob + 6) != HB_TOKEN_BODY_LEN) return HB_TOKEN_ERR_FORMAT;

    const uint16_t siglen = rd16(blob + HB_TOKEN_HDR_LEN);
    if (siglen == 0 || siglen > HB_TOKEN_MAX_SIG) return HB_TOKEN_ERR_FORMAT;
    if (len != (size_t)HB_TOKEN_HDR_LEN + 2u + siglen) return HB_TOKEN_ERR_FORMAT;

    hb_token_t t;
    memset(&t, 0, sizeof t);
    memcpy(t.id, blob + 8, 8);
    if (!copy_field(blob + 16, 24, t.operator_name, sizeof t.operator_name)) return HB_TOKEN_ERR_FORMAT;
    if (!copy_field(blob + 40, 24, t.scope_name, sizeof t.scope_name)) return HB_TOKEN_ERR_FORMAT;
    if (!copy_field(blob + 64, 20, t.cidr, sizeof t.cidr)) return HB_TOKEN_ERR_FORMAT;
    if (!copy_field(blob + 84, 16, t.case_id, sizeof t.case_id)) return HB_TOKEN_ERR_FORMAT;
    t.effects = rd32(blob + 100);
    t.not_before = (int64_t)rd64(blob + 104);
    t.not_after = (int64_t)rd64(blob + 112);
    t.max_session_s = rd32(blob + 120);
    t.key_id = rd32(blob + 124);
    t.monotonic_only = (blob[5] & HB_TOKEN_FLAG_MONOTONIC_ONLY) != 0;

    // An effects mask with a bit this build does not have is a token written for
    // a different product: refuse the whole token rather than run with the bits
    // that happen to line up.
    if (t.effects == 0) return HB_TOKEN_ERR_FORMAT;
    if (t.effects & ~((1u << HB_EFFECT__COUNT) - 1u)) return HB_TOKEN_ERR_FORMAT;
    // Each mode has to carry the bound it claims and nothing ambiguous. A
    // monotonic-only token has no wall window (both instants zero) and must carry
    // a session cap, or it would be unbounded. A wall-window token has a window;
    // it may also carry a cap, which is enforced on top.
    if (t.monotonic_only) {
        if (t.max_session_s == 0) return HB_TOKEN_ERR_FORMAT;
        if (t.not_before != 0 || t.not_after != 0) return HB_TOKEN_ERR_FORMAT;
    } else if (t.not_after <= t.not_before) {
        return HB_TOKEN_ERR_FORMAT;
    }

    if (!vf) return HB_TOKEN_ERR_KEY;
    const hb_token_sig_t vr = vf(blob, HB_TOKEN_HDR_LEN, blob + HB_TOKEN_HDR_LEN + 2, siglen, t.key_id);
    if (vr == HB_TOKEN_SIG_KEY_UNKNOWN) return HB_TOKEN_ERR_KEY;
    if (vr != HB_TOKEN_SIG_OK) return HB_TOKEN_ERR_SIG;

    // From here the bytes are the signer's. Policy is checked on them, and the
    // order is the order the reason is reported in: the clock first, because an
    // expired token that also names a bad scope is, to the operator, expired.
    // The two modes are answered separately and never blended. A token issued for
    // a wall window is refused when the device cannot place that window; it does
    // not fall back to the session cap, because that would be a different
    // authorisation from the one the operator signed.
    /* The clock rule belongs to the mode that needs a clock. A wall-window token
     * cannot be placed without one; a session-cap token is bounded by the
     * monotonic timer, which exists on a device that has never seen SNTP, and
     * hb_token.h documents that mode as the one that "runs without a clock". The
     * unset check used to sit above the branch and refused exactly that mode. */
    if (!t.monotonic_only) {
        if (clock != HB_CLOCK_SNTP || now_unix < 0) return HB_TOKEN_ERR_CLOCK;
        if (now_unix < t.not_before) return HB_TOKEN_ERR_NOT_YET;
        if (now_unix > t.not_after) return HB_TOKEN_ERR_EXPIRED;
        /* Both instants are raw int64 out of the signed blob. Negative ones are not instants, and a
         * window with no maximum is not a bound: the span computed from it in hb_scope_install_token
         * multiplied by 1000 wraps uint64 for a large enough not_after, and the scope then either died
         * at once or never expired. Refused as a field the format does not allow, which is what it is. */
        if (t.not_before < 0 || t.not_after < 0) return HB_TOKEN_ERR_FORMAT;
        if (t.not_after - t.not_before > HB_TOKEN_MAX_WINDOW_S) return HB_TOKEN_ERR_FORMAT;
        if (t.not_after - now_unix > HB_TOKEN_MAX_WINDOW_S) return HB_TOKEN_ERR_FORMAT;
    }

    if (hb_token_parse_cidr(t.cidr, &t.net_be, &t.mask_be) != HB_OK) return HB_TOKEN_ERR_SCOPE;
    /* The /0 refusal lives here and not in hb_token_parse_cidr, because the parser
     * returns mask 0 both for an explicit "/0" and for an empty prefix ("1.2.3.4/"),
     * and returns /32 for a bare address - so moving the guard into the parser would
     * silently change what a bare address means. */
    if (t.mask_be == 0) return HB_TOKEN_ERR_SCOPE;   // a /0 is never an authorised scope

    if (out) *out = t;
    return HB_TOKEN_OK;
}

hb_token_status_t hb_token_covers(const hb_token_t *t, hb_effect_t e,
                                  uint32_t target_ip_be, int64_t now_unix,
                                  hb_clock_t clock)
{
    if (!t) return HB_TOKEN_ERR_FORMAT;
    if ((unsigned)e >= (unsigned)HB_EFFECT__COUNT) return HB_TOKEN_ERR_EFFECT;
    if ((t->effects & (1u << (unsigned)e)) == 0) return HB_TOKEN_ERR_EFFECT;

    /* Same rule as verify: only the mode that reads a wall clock needs one. */
    if (!t->monotonic_only) {
        if (clock != HB_CLOCK_SNTP || now_unix < 0) return HB_TOKEN_ERR_CLOCK;
        if (now_unix < t->not_before) return HB_TOKEN_ERR_NOT_YET;
        if (now_unix > t->not_after) return HB_TOKEN_ERR_EXPIRED;
    }

    // A target of zero means the effect does not name one (a card write, an IR
    // frame, an app launch). A named target has to fall inside the scope the token
    // names.
    //
    // The 18 Dec audit, item 17: this comment used to say the skip was safe because the gate refuses a
    // network-bearing effect that names no target, naming hb_gate_effect_needs_target() as the guard. That
    // classifier exists and is total, but the gate does not call it, and the gate has no field recording whether a
    // target was named - so the guard this comment promised was not there, and the next reader would have trusted
    // it. What is true: nothing is exploitable today because every effect that needs a target is refused by the
    // register before the token is consulted, and host/tests/test_gate.c asserts that coupling. If an allowed
    // effect that needs a target is ever added, the coupling fails there rather than being caught here.
    if (target_ip_be && (target_ip_be & t->mask_be) != t->net_be) return HB_TOKEN_ERR_TARGET;
    // The wall window above is the only bound this function applies. The session cap is not checked here: it lives
    // in hb_scope_token_valid() (hb_scope.c), and the gate reaches both by pairing this call with scope_confirmed.
    // A caller that asks this module directly gets a yes for a token whose cap has run out, so the pairing is the
    // bound and not this function. One bound, two files, joined by the caller - written down here because the join
    // is the part a reader cannot see from either side.
    return HB_TOKEN_OK;
}

static uint32_t bswap32(uint32_t v)
{
    return ((v & 0x000000FFu) << 24) | ((v & 0x0000FF00u) << 8) |
           ((v & 0x00FF0000u) >> 8) | ((v & 0xFF000000u) >> 24);
}

hb_result_t hb_token_parse_cidr(const char *cidr, uint32_t *net_be, uint32_t *mask_be)
{
    /* buf below is 20 bytes; a 20-character scope would be truncated to 19 silently.
     * Benign today - the only thing a 20th byte can add is trailing junk the parser
     * ignores - and one line stops it becoming a divergence the day the field grows. */
    if (cidr && strlen(cidr) >= 20) return HB_ERR_ARG;
    if (!cidr || !net_be || !mask_be) return HB_ERR_ARG;
    char buf[20];
    snprintf(buf, sizeof(buf), "%s", cidr);
    char *slash = strchr(buf, '/');
    int bits = 32;
    if (slash) {
        /* Q409 closed: atoi() stopped at the first non-digit, so "/24junk" was 24 and the rest was ignored. The
         * prefix length decides which addresses a token covers, so it is read as digits to the end and
         * nothing else. */
        *slash = 0;
        const char *bp = slash + 1;
        if (!*bp || strlen(bp) > 2) return HB_ERR_ARG;
        for (const char *q = bp; *q; q++) if (*q < '0' || *q > '9') return HB_ERR_ARG;
        bits = atoi(bp);
        if (bits < 0 || bits > 32) return HB_ERR_ARG;
    }
    unsigned a = 0, b = 0, c = 0, d = 0;
    int used = 0;
    /* The same defect on the address: sscanf stopped after the fourth number, so "1.2.3.4junk" parsed as
     * 1.2.3.4 and the token covered a network it did not name. %n says where the match ended, and the end
     * has to be the end. */
    if (sscanf(buf, "%u.%u.%u.%u%n", &a, &b, &c, &d, &used) != 4) return HB_ERR_ARG;
    if (used <= 0 || buf[used] != '\0') return HB_ERR_ARG;
    if (a > 255 || b > 255 || c > 255 || d > 255) return HB_ERR_ARG;
    uint32_t host = (a << 24) | (b << 16) | (c << 8) | d;
    uint32_t mask = bits == 0 ? 0u : (0xFFFFFFFFu << (32 - bits));
    *net_be = bswap32(host) & bswap32(mask);
    *mask_be = bswap32(mask);
    return HB_OK;
}

void hb_token_id_hex(const hb_token_t *t, char out[17])
{
    static const char hx[] = "0123456789abcdef";
    for (int i = 0; i < 8; i++) {
        out[i * 2] = hx[(t->id[i] >> 4) & 0xf];
        out[i * 2 + 1] = hx[t->id[i] & 0xf];
    }
    out[16] = '\0';
}

hb_token_status_t hb_token_peek_key_id(const uint8_t *blob, size_t len, uint32_t *key_id)
{
    if (!blob || !key_id) return HB_TOKEN_ERR_FORMAT;
    if (len < HB_TOKEN_HDR_LEN) return HB_TOKEN_ERR_FORMAT;
    if (memcmp(blob, HB_TOKEN_MAGIC, 4) != 0) return HB_TOKEN_ERR_FORMAT;
    if (blob[4] != HB_TOKEN_VERSION) return HB_TOKEN_ERR_FORMAT;
    if (blob[5] & ~HB_TOKEN_FLAG_MONOTONIC_ONLY) return HB_TOKEN_ERR_FORMAT;   /* unknown flag: refuse */
    const uint16_t blen = (uint16_t)(blob[6] | (blob[7] << 8));
    if (blen != HB_TOKEN_BODY_LEN) return HB_TOKEN_ERR_FORMAT;
    *key_id = (uint32_t)blob[124] | ((uint32_t)blob[125] << 8) |
              ((uint32_t)blob[126] << 16) | ((uint32_t)blob[127] << 24);
    return HB_TOKEN_OK;
}
