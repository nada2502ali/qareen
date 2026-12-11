// deps: ../../components/qareen/src/core/hb_token.c
// Host tests for the signed scope token: the format, the window, the scope, and
// the rule that a valid token is not a blanket yes.
//
// The signature here is a 32-bit FNV-1a of the signed bytes, not ECDSA. That is
// deliberate and it is the one thing in this file that is a stand-in: it proves
// the wiring (the signed range is the header plus the body, and a single flipped
// byte is caught) without pulling a crypto stack into a host build. The device
// verifies with mbedtls P-256 through hb_crypto_verify_msg, and that path is
// exercised by the device build, not by this file.
#include <stdio.h>
#include <string.h>
#include "hb_token.h"

static int failures, checks;

static void expect(const char *what, hb_token_status_t got, hb_token_status_t want)
{
    checks++;
    if (got != want) {
        failures++;
        printf("FAIL %s: got %s, want %s\n", what, hb_token_status_name(got),
               hb_token_status_name(want));
    }
}

static uint32_t fnv(const uint8_t *p, size_t n)
{
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < n; i++) { h ^= p[i]; h *= 16777619u; }
    return h;
}

static hb_token_sig_t fake_verify(const uint8_t *msg, size_t len, const uint8_t *sig,
                                  size_t siglen, uint32_t key_id)
{
    if (key_id != 7u) return HB_TOKEN_SIG_KEY_UNKNOWN;   // only key 7 is on this "device"
    if (siglen != 4) return HB_TOKEN_SIG_BAD;
    const uint32_t want = fnv(msg, len);
    const uint32_t got = ((uint32_t)sig[0] << 24) | ((uint32_t)sig[1] << 16) |
                         ((uint32_t)sig[2] << 8) | sig[3];
    return got == want ? HB_TOKEN_SIG_OK : HB_TOKEN_SIG_BAD;
}

static void wr16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void wr32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}
static void wr64(uint8_t *p, uint64_t v) { wr32(p, (uint32_t)v); wr32(p + 4, (uint32_t)(v >> 32)); }
static void put_field(uint8_t *p, size_t n, const char *s)
{
    memset(p, 0, n);
    memcpy(p, s, strlen(s) < n - 1 ? strlen(s) : n - 1);
}

// Build a token. Everything a vector wants to bend is a parameter.
static size_t build(uint8_t *b, const char *cidr, uint32_t effects, int64_t nb, int64_t na,
                    uint32_t session_s, uint32_t key_id, uint8_t flags)
{
    memset(b, 0, HB_TOKEN_MAX_LEN);
    memcpy(b, HB_TOKEN_MAGIC, 4);
    b[4] = HB_TOKEN_VERSION;
    b[5] = flags;
    wr16(b + 6, HB_TOKEN_BODY_LEN);
    for (int i = 0; i < 8; i++) b[8 + i] = (uint8_t)(0x10 + i);
    put_field(b + 16, 24, "QAREEN OPERATOR");
    put_field(b + 40, 24, "lab-assessment");
    put_field(b + 64, 20, cidr);
    put_field(b + 84, 16, "CASE-0001");
    wr32(b + 100, effects);
    wr64(b + 104, (uint64_t)nb);
    wr64(b + 112, (uint64_t)na);
    wr32(b + 120, session_s);
    wr32(b + 124, key_id);
    const uint32_t h = fnv(b, HB_TOKEN_HDR_LEN);
    const uint8_t sig[4] = { (uint8_t)(h >> 24), (uint8_t)(h >> 16), (uint8_t)(h >> 8), (uint8_t)h };
    wr16(b + HB_TOKEN_HDR_LEN, 4);
    memcpy(b + HB_TOKEN_HDR_LEN + 2, sig, 4);
    return HB_TOKEN_HDR_LEN + 2 + 4;
}

int main(void)
{
    uint8_t b[HB_TOKEN_MAX_LEN];
    hb_token_t t;
    const int64_t now = 1767225600;   // 2026-01-01T00:00:00Z
    const uint32_t all = (1u << HB_EFFECT__COUNT) - 1u;

    size_t n = build(b, "192.168.1.0/24", all, now - 60, now + 3600, 1800, 7, 0);
    expect("valid token, sntp, inside window",
           hb_token_verify(b, n, fake_verify, now, HB_CLOCK_SNTP, &t), HB_TOKEN_OK);
    checks++;
    if (strcmp(t.operator_name, "QAREEN OPERATOR") != 0 || strcmp(t.cidr, "192.168.1.0/24") != 0 ||
        t.max_session_s != 1800 || t.key_id != 7) {
        failures++;
        printf("FAIL parsed fields: operator '%s' cidr '%s' session %u key %u\n",
               t.operator_name, t.cidr, (unsigned)t.max_session_s, (unsigned)t.key_id);
    }

    /* The high byte of both 16-bit length fields. Every token in this file had a zero
     * there, so five mutants of rd16's `p[1] << 8` - to << 0, << 1, << 9, << 7 and a
     * negative shift - survived, and a negative shift is undefined behaviour the suite
     * passed. A body length of 0x0878 reads as 2168 and must be refused; with the shift
     * dropped it reads as 120, which is exactly the length the format expects, so the
     * token would parse. */
    {
        uint8_t hb[HB_TOKEN_MAX_LEN];   // its own buffer: `b` is still in use below
        size_t hn = build(hb, "192.168.1.0/24", all, now - 60, now + 3600, 1800, 7, 0);
        hb[7] = 0x08;
        expect("body length with a non-zero high byte",
               hb_token_verify(hb, hn, fake_verify, now, HB_CLOCK_SNTP, NULL),
               HB_TOKEN_ERR_FORMAT);
        hn = build(hb, "192.168.1.0/24", all, now - 60, now + 3600, 1800, 7, 0);
        hb[HB_TOKEN_HDR_LEN + 1] = 0x01;
        expect("signature length with a non-zero high byte",
               hb_token_verify(hb, hn, fake_verify, now, HB_CLOCK_SNTP, NULL),
               HB_TOKEN_ERR_FORMAT);
    }
    /* What no test can kill, recorded rather than chased: `p[1] << 7` and `p[1] << 9`
     * stay equivalent on these two fields, because a non-zero high byte shifts to 128 or
     * more, and both the real length and the mutated one are out of range there. */

    expect("expired", hb_token_verify(b, n, fake_verify, now + 7200, HB_CLOCK_SNTP, NULL),
           HB_TOKEN_ERR_EXPIRED);
    expect("not valid yet", hb_token_verify(b, n, fake_verify, now - 3600, HB_CLOCK_SNTP, NULL),
           HB_TOKEN_ERR_NOT_YET);
    expect("no trusted clock", hb_token_verify(b, n, fake_verify, now, HB_CLOCK_UNSET, NULL),
           HB_TOKEN_ERR_CLOCK);
    // A wall-window token does not degrade onto a monotonic clock: the window it
    // was issued for cannot be placed, so it is refused rather than quietly
    // continuing under a bound the operator never signed.
    expect("wall token on a monotonic clock",
           hb_token_verify(b, n, fake_verify, now, HB_CLOCK_MONOTONIC, NULL),
           HB_TOKEN_ERR_CLOCK);
    expect("wall token on a monotonic clock, window passed",
           hb_token_verify(b, n, fake_verify, now + 7200, HB_CLOCK_MONOTONIC, NULL),
           HB_TOKEN_ERR_CLOCK);

    /* rd64's high half. Every token in this file kept both instants under 2^32, so
     * rd32(p+4) << 32 could be mutated to << 0, << -1 or << 33 and nothing noticed:
     * five survivors in one slice, one cause. A window that lives entirely above 2^32
     * makes the high half load-bearing - read it wrong and a valid token is refused. */
    const int64_t big = (int64_t)1 << 32;
    n = build(b, "192.168.1.0/24", all, big + 100, big + 5000, 0, 7, 0);
    expect("a window above 2^32, now inside it",
           hb_token_verify(b, n, fake_verify, big + 1000, HB_CLOCK_SNTP, &t), HB_TOKEN_OK);
    checks++;
    if (t.not_before != big + 100 || t.not_after != big + 5000) {
        failures++;
        printf("FAIL window above 2^32: not_before %ld not_after %ld\n",
               (long)t.not_before, (long)t.not_after);
    }
    expect("a window above 2^32, now before it",
           hb_token_verify(b, n, fake_verify, big + 50, HB_CLOCK_SNTP, NULL),
           HB_TOKEN_ERR_NOT_YET);
    expect("a window above 2^32, now after it",
           hb_token_verify(b, n, fake_verify, big + 6000, HB_CLOCK_SNTP, NULL),
           HB_TOKEN_ERR_EXPIRED);

    /* The lifetime bound. not_after is a raw int64 out of the signed blob and nothing bounded it from
     * above: a minter sending minutes=307445734561824 made the span wrap to a 5.8e11-year lifetime, and two
     * minutes more wrapped the same product to an 8.4-second scope. The device printed "authorised by
     * token" in both cases and the gate refused every effect, which is a gate closing early for a reason
     * nobody can see. Refused at verify as a field the format does not allow. */
    n = build(b, "192.168.1.0/24", all, now - 60, (int64_t)307445734561824LL * 60, 0, 7, 0);
    expect("an extreme not_after is refused, not wrapped",
           hb_token_verify(b, n, fake_verify, now, HB_CLOCK_SNTP, NULL), HB_TOKEN_ERR_FORMAT);
    n = build(b, "192.168.1.0/24", all, now - 60, (int64_t)307445734561826LL * 60, 0, 7, 0);
    expect("two minutes past the wrap is refused the same way",
           hb_token_verify(b, n, fake_verify, now, HB_CLOCK_SNTP, NULL), HB_TOKEN_ERR_FORMAT);
    n = build(b, "192.168.1.0/24", all, now - 60, now - 60 + HB_TOKEN_MAX_WINDOW_S, 0, 7, 0);
    expect("a window of exactly the maximum is accepted",
           hb_token_verify(b, n, fake_verify, now, HB_CLOCK_SNTP, NULL), HB_TOKEN_OK);
    n = build(b, "192.168.1.0/24", all, now - 60, now - 60 + HB_TOKEN_MAX_WINDOW_S + 1, 0, 7, 0);
    expect("one second over the maximum is refused",
           hb_token_verify(b, n, fake_verify, now, HB_CLOCK_SNTP, NULL), HB_TOKEN_ERR_FORMAT);
    /* Both bounds, so a short window far in the future cannot slip through either: the remaining lifetime
     * is what the install path multiplies. */
    n = build(b, "192.168.1.0/24", all, now - 10, now + 2 * HB_TOKEN_MAX_WINDOW_S, 0, 7, 0);
    expect("a window twice the maximum is refused",
           hb_token_verify(b, n, fake_verify, now, HB_CLOCK_SNTP, NULL), HB_TOKEN_ERR_FORMAT);

    // The other mode: issued as a session cap with no wall window at all. It runs
    // where there is no disciplined clock, and only that mode does.
    n = build(b, "192.168.1.0/24", all, 0, 0, 900, 7, HB_TOKEN_FLAG_MONOTONIC_ONLY);
    /* The mode the header calls "runs without a clock" has to survive a device
     * that has never seen SNTP. It used to be refused here, and the gate then
     * judged a partial copy of it and called it expired: a session-cap token
     * authorised nothing, ever (Q06). */
    expect("session-cap token, no clock at all",
           hb_token_verify(b, n, fake_verify, -1, HB_CLOCK_UNSET, &t), HB_TOKEN_OK);
    expect("session-cap token covers an effect with no clock",
           hb_token_covers(&t, HB_EFFECT_GPIO_DRIVE, 0, -1, HB_CLOCK_UNSET), HB_TOKEN_OK);
    expect("session-cap token still refuses a target outside its scope",
           hb_token_covers(&t, HB_EFFECT_GPIO_DRIVE, 0x0A000001u, -1, HB_CLOCK_UNSET),
           HB_TOKEN_ERR_TARGET);
    expect("session-cap token, monotonic clock",
           hb_token_verify(b, n, fake_verify, -1, HB_CLOCK_MONOTONIC, &t), HB_TOKEN_OK);
    checks++;
    if (!t.monotonic_only || t.max_session_s != 900 || t.not_after != 0) {
        failures++;
        printf("FAIL session-cap fields: mode %d cap %u after %ld\n", (int)t.monotonic_only,
               (unsigned)t.max_session_s, (long)t.not_after);
    }
    expect("session-cap token, sntp clock",
           hb_token_verify(b, n, fake_verify, now, HB_CLOCK_SNTP, NULL), HB_TOKEN_OK);
    n = build(b, "192.168.1.0/24", all, 0, 0, 0, 7, HB_TOKEN_FLAG_MONOTONIC_ONLY);
    expect("session-cap token with no cap", hb_token_verify(b, n, fake_verify, -1, HB_CLOCK_MONOTONIC, NULL),
           HB_TOKEN_ERR_FORMAT);
    n = build(b, "192.168.1.0/24", all, now - 60, now + 3600, 900, 7, HB_TOKEN_FLAG_MONOTONIC_ONLY);
    expect("session-cap token that also carries a window",
           hb_token_verify(b, n, fake_verify, -1, HB_CLOCK_MONOTONIC, NULL), HB_TOKEN_ERR_FORMAT);
    n = build(b, "192.168.1.0/24", all, now - 60, now + 3600, 1800, 7, 0x02);
    expect("a flag this build does not have",
           hb_token_verify(b, n, fake_verify, now, HB_CLOCK_SNTP, NULL), HB_TOKEN_ERR_FORMAT);

    // One flipped byte in the body is caught by the signature, and so is one in
    // the header: the signed range is both.
    n = build(b, "192.168.1.0/24", all, now - 60, now + 3600, 1800, 7, 0);
    b[30] ^= 0x01;
    expect("body byte flipped", hb_token_verify(b, n, fake_verify, now, HB_CLOCK_SNTP, NULL),
           HB_TOKEN_ERR_SIG);
    b[30] ^= 0x01;
    b[5] = 0x01;   // an unknown flag must refuse, not be ignored
    expect("unknown flag", hb_token_verify(b, n, fake_verify, now, HB_CLOCK_SNTP, NULL),
           HB_TOKEN_ERR_FORMAT);

    n = build(b, "192.168.1.0/24", all, now - 60, now + 3600, 1800, 9, 0);
    expect("key the device does not hold", hb_token_verify(b, n, fake_verify, now, HB_CLOCK_SNTP, NULL),
           HB_TOKEN_ERR_KEY);

    n = build(b, "0.0.0.0/0", all, now - 60, now + 3600, 1800, 7, 0);
    expect("a /0 scope", hb_token_verify(b, n, fake_verify, now, HB_CLOCK_SNTP, NULL),
           HB_TOKEN_ERR_SCOPE);

    n = build(b, "192.168.1.0/24", 1u << 30, now - 60, now + 3600, 1800, 7, 0);
    expect("effect bit this build does not have",
           hb_token_verify(b, n, fake_verify, now, HB_CLOCK_SNTP, NULL), HB_TOKEN_ERR_FORMAT);

    n = build(b, "192.168.1.0/24", all, now + 100, now + 100, 1800, 7, 0);
    expect("empty window", hb_token_verify(b, n, fake_verify, now, HB_CLOCK_SNTP, NULL),
           HB_TOKEN_ERR_FORMAT);

    n = build(b, "192.168.1.0/24", all, now - 60, now + 3600, 1800, 7, 0);
    b[0] = 'X';
    expect("not a token", hb_token_verify(b, n, fake_verify, now, HB_CLOCK_SNTP, NULL),
           HB_TOKEN_ERR_FORMAT);
    n = build(b, "192.168.1.0/24", all, now - 60, now + 3600, 1800, 7, 0);
    expect("truncated", hb_token_verify(b, n - 1, fake_verify, now, HB_CLOCK_SNTP, NULL),
           HB_TOKEN_ERR_FORMAT);
    expect("a header alone", hb_token_verify(b, 40, fake_verify, now, HB_CLOCK_SNTP, NULL),
           HB_TOKEN_ERR_FORMAT);

    // A valid token that names one effect must not unlock another, and a target
    // outside the scope it names must not pass. This is the "not a blanket yes"
    // rule, and it is the vector that fails if someone ever makes the token a
    // boolean again.
    n = build(b, "192.168.1.0/24", 1u << HB_EFFECT_CARD_WRITE, now - 60, now + 3600, 1800, 7, 0);
    expect("install a card-write token", hb_token_verify(b, n, fake_verify, now, HB_CLOCK_SNTP, &t),
           HB_TOKEN_OK);
    expect("card write is covered", hb_token_covers(&t, HB_EFFECT_CARD_WRITE, 0, now, HB_CLOCK_SNTP),
           HB_TOKEN_OK);
    expect("radio tx is not covered", hb_token_covers(&t, HB_EFFECT_RADIO_TX, 0, now, HB_CLOCK_SNTP),
           HB_TOKEN_ERR_EFFECT);
    expect("erase is not covered", hb_token_covers(&t, HB_EFFECT_ERASE, 0, now, HB_CLOCK_SNTP),
           HB_TOKEN_ERR_EFFECT);

    n = build(b, "192.168.1.0/24", all, now - 60, now + 3600, 1800, 7, 0);
    hb_token_verify(b, n, fake_verify, now, HB_CLOCK_SNTP, &t);
    // 192.168.1.77 and 10.0.0.5 in network byte order, the way the radio path
    // hands them over.
    const uint8_t ip_in[4] = { 192, 168, 1, 77 };
    const uint8_t ip_out[4] = { 10, 0, 0, 5 };
    uint32_t a_in, a_out;
    memcpy(&a_in, ip_in, 4);
    memcpy(&a_out, ip_out, 4);
    expect("target inside the scope", hb_token_covers(&t, HB_EFFECT_SCOPED_APP, a_in, now, HB_CLOCK_SNTP),
           HB_TOKEN_OK);
    expect("target outside the scope", hb_token_covers(&t, HB_EFFECT_SCOPED_APP, a_out, now, HB_CLOCK_SNTP),
           HB_TOKEN_ERR_TARGET);
    expect("token expired since install",
           hb_token_covers(&t, HB_EFFECT_SCOPED_APP, a_in, now + 7200, HB_CLOCK_SNTP),
           HB_TOKEN_ERR_EXPIRED);


    /* Every status has a name, every name is a word, and no two statuses share one.
     * The boundary: the words themselves are prose and are NOT pinned - a mutant that
     * changes "expired" to "not valid" is not a defect worth a test, and pinning prose
     * makes the suite fail every time someone improves a sentence. What is pinned is
     * that a name exists and that no two statuses share one.
     * Mutation found this hole: three mutants replaced a status name with "" and the
     * suite passed all three, because nothing asserted what the console prints. */
    {
        static const hb_token_status_t all[] = {
            HB_TOKEN_OK, HB_TOKEN_ERR_FORMAT, HB_TOKEN_ERR_KEY, HB_TOKEN_ERR_SIG,
            HB_TOKEN_ERR_CLOCK, HB_TOKEN_ERR_NOT_YET, HB_TOKEN_ERR_EXPIRED,
            HB_TOKEN_ERR_SCOPE, HB_TOKEN_ERR_EFFECT, HB_TOKEN_ERR_TARGET,
        };
        for (unsigned a = 0; a < sizeof all / sizeof all[0]; a++) {
            const char *n = hb_token_status_name(all[a]);
            checks++;
            if (!n || !n[0]) { failures++; printf("FAIL status %u has no name\n", a); }
            for (unsigned b = a + 1; b < sizeof all / sizeof all[0]; b++) {
                checks++;
                const char *m = hb_token_status_name(all[b]);
                if (n && m && strcmp(n, m) == 0) {
                    failures++;
                    printf("FAIL statuses %u and %u are both '%s'\n", a, b, n);
                }
            }
        }
    }

    /* --- the peek the first-use screen uses (C01/Q401 closed) ---------------------------------------
     *
     * hb_token_peek_key_id() reads the key id out of the header and checks the magic, the version
     * and the body length. It does not check the signature, the clock or the scope, and the first
     * case here is what proves it: a token whose signature byte is flipped still peeks as key 7
     * while hb_token_verify() refuses it. If this function ever started verifying, the first-use
     * screen would be printing a verdict it never asked for - and a test that only fed it a good
     * token would not notice. */
    {
        uint32_t id = 0;
        uint8_t bad[HB_TOKEN_MAX_LEN];
        size_t bn = build(bad, "192.168.1.0/24", all, now - 60, now + 3600, 1800, 7, 0);
        bad[HB_TOKEN_HDR_LEN + 2] ^= 0xff;   /* the signature, not the header */
        checks++;
        if (hb_token_verify(bad, bn, fake_verify, now, HB_CLOCK_SNTP, NULL) != HB_TOKEN_ERR_SIG) {
            failures++;
            printf("FAIL the corrupted token used by the peek case is not refused by verify\n");
        }
        expect("a corrupted token still peeks its key id", hb_token_peek_key_id(bad, bn, &id),
               HB_TOKEN_OK);
        checks++;
        if (id != 7) { failures++; printf("FAIL peek read key %u, want 7\n", (unsigned)id); }

        /* The id is the file's claim, not the device's key list: a token naming key 9 peeks as 9
         * and is refused by the verifier. */
        size_t n9 = build(b, "192.168.1.0/24", all, now - 60, now + 3600, 1800, 9, 0);
        checks++;
        if (hb_token_peek_key_id(b, n9, &id) != HB_TOKEN_OK || id != 9) {
            failures++;
            printf("FAIL peek on a token naming key 9 read %u\n", (unsigned)id);
        }

        /* A file that is not a token, and a token cut short, are refused rather than read. */
        uint8_t junk[16];
        memset(junk, 0x41, sizeof junk);
        expect("a file that is not a token does not peek",
               hb_token_peek_key_id(junk, sizeof junk, &id), HB_TOKEN_ERR_FORMAT);
        size_t tn = build(b, "192.168.1.0/24", all, now - 60, now + 3600, 1800, 7, 0);
        expect("a token cut before its header does not peek",
               hb_token_peek_key_id(b, HB_TOKEN_HDR_LEN - 1, &id), HB_TOKEN_ERR_FORMAT);
        expect("a token peeked with nowhere to put the id does not peek",
               hb_token_peek_key_id(b, tn, NULL), HB_TOKEN_ERR_FORMAT);
        uint8_t hb2[HB_TOKEN_MAX_LEN];
        size_t hn = build(hb2, "192.168.1.0/24", all, now - 60, now + 3600, 1800, 7, 0);
        hb2[6] = 0x77;
        expect("a body length the format does not allow does not peek",
               hb_token_peek_key_id(hb2, hn, &id), HB_TOKEN_ERR_FORMAT);
        hb2[6] = (uint8_t)HB_TOKEN_BODY_LEN;
        hb2[0] = 'X';
        expect("a file whose magic is wrong does not peek",
               hb_token_peek_key_id(hb2, hn, &id), HB_TOKEN_ERR_FORMAT);
    }

    /* Q793: every status code's sentence. The mutation run on this file left 24 mutants alive and every one of them was
     * in hb_token_status_name() - the switch that turns a code into the words a page shows. A suite that never reads that
     * function accepts a token that refuses with an empty line, which is the one thing a refusal may not do. */
    {
        static const struct { hb_token_status_t code; const char *says; } SAYS[] = {
            { HB_TOKEN_OK,          "authorised" },
            { HB_TOKEN_ERR_FORMAT,  "not a token" },
            { HB_TOKEN_ERR_KEY,     "signed by a key this device does not hold" },
            { HB_TOKEN_ERR_SIG,     "signature does not verify" },
            { HB_TOKEN_ERR_CLOCK,   "no trusted clock, so an expiry cannot be checked" },
            { HB_TOKEN_ERR_NOT_YET, "not valid yet" },
            { HB_TOKEN_ERR_EXPIRED, "expired" },
            { HB_TOKEN_ERR_SCOPE,   "scope refused" },
            { HB_TOKEN_ERR_EFFECT,  "this token does not cover that action" },
            { HB_TOKEN_ERR_TARGET,  "target outside the scope this token names" },
        };
        for (size_t i = 0; i < sizeof SAYS / sizeof SAYS[0]; i++) {
            const char *got = hb_token_status_name(SAYS[i].code);
            expect(SAYS[i].says, got != NULL && strcmp(got, SAYS[i].says) == 0, 1);
        }
        /* A code the enum does not name still says something: the default arm is the one a future code lands on. */
        const char *dflt = hb_token_status_name((hb_token_status_t)9999);
        expect("a code the enum does not name still says something", dflt != NULL && dflt[0] != 0, 1);
    }

    printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
