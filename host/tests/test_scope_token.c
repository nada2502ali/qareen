// deps: ../../components/qareen/src/core/hb_scope.c ../../components/qareen/src/core/hb_token.c ../tests/stub_hal.c ../tests/stub_log.c
// libs: mbedcrypto
// An operator's name reaches the scope through the token, and the scope cuts it to a field width.
//
// That width is in bytes and the name is user data, so a cut can land inside a character: the stored name is
// then not text any more, and every screen and record that carries it carries a fragment. The site was wired to
// hb_utf8_prefix and the helper has its own suite; this one walks the real path instead - a signed token, the
// real verifier door, the scope's own store - because a helper that is tested and not called is the shape that
// bit this tree all night.
//
// The signature is a 32-bit FNV-1a of the header, as test_token.c uses: it proves the wiring without pulling a
// crypto stack into a host build. The device verifies with mbedtls through hb_crypto_verify_msg.
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include "hb_scope.h"
#include "hb_token.h"
#include "hb_time.h"
#include "hb_event.h"
#include "hb_evidence.h"

static int checks, failures;

static void expect(const char *what, int ok)
{
    checks++;
    if (!ok) { failures++; printf("FAIL %s\n", what); }
}

/* The three services the scope calls and this suite replaces, named so a reader can see what is a stub. */
/* Q321 closed: the scope reaches a record path now. The suite counts the records and keeps the last one; nothing here
 * writes a card, because what is under test is when a record is written, not how it lands. */
static int s_records;
static char s_last_record[256];
hb_result_t hb_evidence_write(const char *filename, const void *data, size_t len, const char *source,
                              char *out_sha, size_t sha_len)
{
    (void)filename; (void)source;
    if (out_sha && sha_len) out_sha[0] = 0;
    s_records++;
    const size_t n = len < sizeof s_last_record - 1 ? len : sizeof s_last_record - 1;
    memcpy(s_last_record, data, n);
    s_last_record[n] = 0;
    return HB_OK;
}

hb_clock_t hb_time_clock(void) { return HB_CLOCK_SNTP; }
hb_result_t hb_event_publish_simple(hb_ev_type_t t, uint32_t a, uint32_t b)
{ (void)t; (void)a; (void)b; return HB_OK; }

static uint32_t fnv(const uint8_t *p, size_t n)
{
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < n; i++) { h ^= p[i]; h *= 16777619u; }
    return h;
}

hb_result_t hb_crypto_verify_msg(const void *m, size_t l, const uint8_t *sig, size_t sl, uint32_t k)
{
    if (k != 7u) return HB_ERR_MANIFEST_KEY;
    if (sl != 4) return HB_ERR_ARG;
    const uint32_t want = fnv((const uint8_t *)m, l);
    const uint32_t got = ((uint32_t)sig[0] << 24) | ((uint32_t)sig[1] << 16) | ((uint32_t)sig[2] << 8) | sig[3];
    return got == want ? HB_OK : HB_ERR_ARG;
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
    const size_t l = strlen(s);
    memcpy(p, s, l < n - 1 ? l : n - 1);
}

/* A token whose operator name is whatever is handed in. The field is 24 bytes and the name goes in truncated to
 * 23, exactly as a signing tool would leave it. */
static size_t build(uint8_t *b, const char *operator_name, int64_t nb, int64_t na, uint32_t cap_s)
{
    memset(b, 0, HB_TOKEN_MAX_LEN);
    memcpy(b, HB_TOKEN_MAGIC, 4);
    b[4] = HB_TOKEN_VERSION;
    b[5] = 0;
    wr16(b + 6, HB_TOKEN_BODY_LEN);
    for (int i = 0; i < 8; i++) b[8 + i] = (uint8_t)(0x10 + i);
    put_field(b + 16, 24, operator_name);
    put_field(b + 40, 24, "lab-assessment");
    put_field(b + 64, 20, "192.168.1.0/24");
    put_field(b + 84, 16, "CASE-0001");
    wr32(b + 100, (1u << HB_EFFECT__COUNT) - 1u);
    wr64(b + 104, (uint64_t)nb);
    wr64(b + 112, (uint64_t)na);
    wr32(b + 120, cap_s);
    wr32(b + 124, 7);
    const uint32_t h = fnv(b, HB_TOKEN_HDR_LEN);
    const uint8_t sig[4] = { (uint8_t)(h >> 24), (uint8_t)(h >> 16), (uint8_t)(h >> 8), (uint8_t)h };
    wr16(b + HB_TOKEN_HDR_LEN, 4);
    memcpy(b + HB_TOKEN_HDR_LEN + 2, sig, 4);
    return HB_TOKEN_HDR_LEN + 2 + 4;
}

/* Whether every byte in n belongs to a whole character, decided here rather than by the code under test. */
static int whole_characters(const char *s, size_t n)
{
    size_t i = 0;
    while (i < n) {
        const unsigned char c = (unsigned char)s[i];
        size_t len = c < 0x80 ? 1 : (c >> 5) == 0x6 ? 2 : (c >> 4) == 0xE ? 3 : (c >> 3) == 0x1E ? 4 : 0;
        if (!len || i + len > n) return 0;
        for (size_t k = 1; k < len; k++)
            if (((unsigned char)s[i + k] & 0xC0u) != 0x80u) return 0;
        i += len;
    }
    return 1;
}

int main(void)
{
    /* Thirteen Arabic characters, 26 bytes: the field keeps 23, so the cut lands inside the twelfth. */
    const char *long_name = "\xd8\xaa\xd9\x82\xd8\xb1\xd9\x8a\xd8\xb1"
                            "\xd8\xa7\xd9\x84\xd8\xaa\xd9\x82\xd9\x8a\xd9\x8a\xd9\x85"
                            "\xd8\xa7\xd9\x84\xd8\xa3\xd9\x85\xd9\x86\xd9\x8a";
    /* Five characters, 10 bytes: nothing is cut, so this is the control - the fix must not shorten a name that
     * fits. */
    const char *short_name = "\xd8\xaa\xd9\x82\xd8\xb1\xd9\x8a\xd8\xb1";

    hb_scope_init();
    uint8_t b[HB_TOKEN_MAX_LEN];
    const int64_t now = (int64_t)hb_time_unix();

    size_t n = build(b, long_name, now - 60, now + 3600, 1800);
    const hb_result_t r = hb_scope_install_token(b, n);
    expect("a signed token with a name the field cannot hold is accepted", r == HB_OK);
    if (r != HB_OK) printf("  (install returned %d: %s)\n", (int)r, hb_result_name(r));

    const hb_scope_t *s = hb_scope_current();
    const char *stored = s ? s->operator_name : "";
    printf("  stored operator name: '%s'\n", stored);
    const size_t sl = strlen(stored);
    expect("the stored name is whole characters", whole_characters(stored, sl));
    expect("the stored name is shorter than the one signed, so the cut really happened", sl > 0 && sl < 23);
    expect("and it is a prefix of it, byte for byte", sl > 0 && strncmp(stored, long_name, sl) == 0);
    expect("the cut stopped on a boundary rather than one byte in", sl % 2 == 0);

    hb_scope_end();
    hb_scope_init();
    n = build(b, short_name, now - 60, now + 3600, 1800);
    expect("a name that fits is accepted", hb_scope_install_token(b, n) == HB_OK);
    s = hb_scope_current();
    expect("and it is stored whole", s && strcmp(s->operator_name, short_name) == 0);


    /* Q467 closed: the span that becomes the scope's expiry was computed correctly and held by nothing - no suite read
     * expires_ms, so gutting the span (the ternary replaced by the cap alone, the clamp deleted) rebuilt green.
     * These two walk the real install door and read the stored instant.
     *
     * The first is the path the gutting broke: a wall-window token that sets no session cap (max_session_s 0,
     * hb_scope.h:26) takes its span from the token's own remaining lifetime. The stub clock is fixed, so the
     * remaining lifetime is exactly the 3600 s signed here and the stored span is exact rather than approximate. */
    hb_scope_end();
    hb_scope_init();
    n = build(b, short_name, now - 60, now + 3600, 0);
    expect("a token with no session cap is accepted", hb_scope_install_token(b, n) == HB_OK);
    s = hb_scope_current();
    printf("  no cap: span %llu ms\n", (unsigned long long)(s ? s->expires_ms - s->started_ms : 0));
    expect("the scope records that the token set no cap", s && s->max_session_s == 0);
    expect("a token with no cap gives a span of its own remaining lifetime, 3600 s",
           s && s->expires_ms - s->started_ms == 3600ull * 1000ull);

    /* The second is the clamp. A wall-window token may carry a session cap on top of its window and the cap is
     * not bounded by the window, so this is the reachable form of a span past HB_TOKEN_MAX_WINDOW_S: 900000 s
     * signed, 604800 s stored. Without the clamp the span is the signed 900000 s and the assertion below fails. */
    hb_scope_end();
    hb_scope_init();
    n = build(b, short_name, now - 60, now + 3600, 900000);
    expect("a token whose cap is past the window is accepted", hb_scope_install_token(b, n) == HB_OK);
    s = hb_scope_current();
    printf("  capped past the window: span %llu ms\n",
           (unsigned long long)(s ? s->expires_ms - s->started_ms : 0));
    expect("a cap past HB_TOKEN_MAX_WINDOW_S is clamped to it, not stored whole",
           s && s->expires_ms - s->started_ms == (uint64_t)HB_TOKEN_MAX_WINDOW_S * 1000ull);
    expect("and the stored span is shorter than the cap that was signed",
           s && s->expires_ms - s->started_ms < 900000ull * 1000ull);

    /* Q409 closed: a signed token could forge the fields of the authorisation record. copy_field() refused control
     * bytes and admitted the two characters that end a JSON string, and the record is built by interpolating
     * each field with %s - so a token whose operator name carried a quote closed the string early and the
     * record said something the gate never decided. The name is signed here exactly as a signing tool would
     * sign it; the device has to refuse the field rather than write a record that reads as permission. */
    {
        const char *forged = "ops\",\"gated\":true";
        hb_scope_end();
        hb_scope_init();
        n = build(b, forged, now - 60, now + 3600, 0);
        const hb_result_t fr = hb_scope_install_token(b, n);
        printf("  a token whose operator name carries a quote: %d\n", (int)fr);
        expect("a field carrying a JSON quote is refused, not written into a record", fr != HB_OK);
        expect("and no scope was installed from it", hb_scope_current() == NULL || !hb_scope_active());
    }

    /* The CIDR the record carries is parsed by the same kind of reading: sscanf stopped after the fourth
     * number and atoi stopped at the first non-digit, so "1.2.3.4junk" and "1.2.3.4/24junk" both parsed as
     * the network they were not. Each is refused now, and the well-formed forms still parse. */
    {
        uint32_t net = 0, mask = 0;
        expect("a well-formed cidr parses", hb_token_parse_cidr("192.168.1.0/24", &net, &mask) == HB_OK);
        expect("and its mask is a /24", mask == 0x00FFFFFFu);
        expect("a host-only cidr parses", hb_token_parse_cidr("10.0.0.7/32", &net, &mask) == HB_OK);
        expect("a zero-length prefix parses", hb_token_parse_cidr("0.0.0.0/0", &net, &mask) == HB_OK);
        expect("trailing junk after the address is refused",
               hb_token_parse_cidr("192.168.1.0junk/24", &net, &mask) == HB_ERR_ARG);
        expect("trailing junk after the prefix is refused",
               hb_token_parse_cidr("192.168.1.0/24junk", &net, &mask) == HB_ERR_ARG);
        expect("an empty prefix is refused", hb_token_parse_cidr("192.168.1.0/", &net, &mask) == HB_ERR_ARG);
        expect("a prefix past 32 is refused", hb_token_parse_cidr("192.168.1.0/33", &net, &mask) == HB_ERR_ARG);
        expect("a negative prefix is refused", hb_token_parse_cidr("192.168.1.0/-1", &net, &mask) == HB_ERR_ARG);
    }

    printf("test_scope_token: %d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
