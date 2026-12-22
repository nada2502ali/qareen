// deps: ../../components/qareen/src/core/hb_scope.c ../../components/qareen/src/core/hb_token.c ../../components/qareen/src/core/hb_crypto.c ../../components/qareen/src/core/hb_trust.c ../tests/stub_hal.c ../tests/stub_log.c
// libs: mbedcrypto
// The install, end to end: a real ECDSA P-256 signature over a real token, verified by the device's own verifier with a
// key that came from the trust store.
//
// Every other token suite on this host stubs hb_crypto_verify_msg - test_scope_token uses a 32-bit FNV of the header,
// and says so - because pulling a crypto stack into a host build is a cost. The cost of not pulling it is that the path
// the device actually runs was never walked: hb_crypto_keys() to hb_crypto_verify_msg() to hb_scope_install_token_file(),
// with mbedtls doing the arithmetic. This suite pays the cost, which is the decision the queue item asked for: it links
// hb_crypto.c and hb_trust.c and mbedcrypto, and it stubs none of them.
//
// A path that is only proved to accept is half-proved, so there are two refusals here as well as the acceptance:
//
//   1. a token signed by the development key, with that key's public half in the store, installs and confirms the scope
//   2. the same token with one byte of the signature changed is refused, and the scope stays unconfirmed
//   3. the same token naming a key id the store does not hold is refused with the key-unknown status, and the scope stays
//      unconfirmed
//
// The private key is the repository's test-only manifest key (host/tests/fixtures), which exists for exactly this: it is
// named test-only in its own filename and its README, and no device build carries it.
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <stdarg.h>
#include <stdlib.h>
#include <time.h>
#include <sys/stat.h>
#include "hb_scope.h"
#include "hb_token.h"
#include "hb_crypto.h"
#include "hb_trust.h"
#include "hb_config.h"
#include "hb_log.h"

#define KEY_ID 3u
#define FIXTURE_KEY "../tests/fixtures/test-only-manifest-signing.key.pem"
#define FIXTURE_PUB "../tests/fixtures/test-only-manifest-signing.pub.pem"
#define CARD_ROOT "/tmp/hb-e2e-card"

static int s_pass, s_fail;
static void check(const char *what, bool ok)
{
    if (ok) s_pass++;
    else { s_fail++; printf("  FAIL %s\n", what); }
}

/* The device services hb_scope.c calls that a host build cannot have: a record path and an event bus. Both are inputs,
 * not logic, and they are the same two test_scope_token replaces. The verifier is NOT stubbed here. */
hb_result_t hb_evidence_write(const char *name, const void *data, size_t len, const char *source,
                              char *out_sha, size_t sha_len)
{
    (void)name; (void)data; (void)len; (void)source;
    if (out_sha != NULL && sha_len > 2) { out_sha[0] = 'a'; out_sha[1] = 'b'; out_sha[2] = '\0'; }
    return HB_OK;
}

/* The first trust offer asks whether a case exists and opens one when it does not. This suite does not link the
 * evidence module, so it answers both, in the shape the harness answers them: a device that has a case. */
const char *hb_evidence_case(void) { return "CASE-0001"; }
hb_result_t hb_evidence_case_new(const char *name) { (void)name; return HB_OK; }
static int64_t s_now;
/* A disciplined clock, because a wall-window token is refused wherever the window cannot be evaluated - and the point
 * of this suite is the signature, not the clock. The instant itself comes from stub_hal's hb_time_unix. */
hb_clock_t hb_time_clock(void) { return HB_CLOCK_SNTP; }
hb_result_t hb_event_publish_simple(hb_ev_type_t t, uint32_t a, uint32_t b) { (void)t; (void)a; (void)b; return HB_OK; }

static char *slurp(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    char *buf = malloc((size_t)n + 1);
    if (!buf || fread(buf, 1, (size_t)n, f) != (size_t)n) { free(buf); fclose(f); return NULL; }
    buf[n] = 0; fclose(f);
    return buf;
}

static void put16(uint8_t *b, size_t at, uint16_t v) { b[at] = (uint8_t)(v & 0xff); b[at + 1] = (uint8_t)(v >> 8); }
static void put32(uint8_t *b, size_t at, uint32_t v) { for (int i = 0; i < 4; i++) b[at + i] = (uint8_t)((v >> (8 * i)) & 0xff); }
static void put64(uint8_t *b, size_t at, long long v) { for (int i = 0; i < 8; i++) b[at + i] = (uint8_t)(((unsigned long long)v >> (8 * i)) & 0xff); }

/* One token, signed with the development key. `key_id` is what the token names; the caller decides what the store holds. */
static size_t mint(uint8_t *b, uint32_t key_id, const char *priv_pem, size_t *sig_len)
{
    memset(b, 0, HB_TOKEN_MAX_LEN);
    memcpy(b, HB_TOKEN_MAGIC, 4);
    b[4] = HB_TOKEN_VERSION;
    b[5] = 0;
    put16(b, 6, HB_TOKEN_BODY_LEN);
    put64(b, 8, 4242);
    snprintf((char *)b + 16, 24, "%s", "operator");
    snprintf((char *)b + 40, 24, "%s", "lab");
    snprintf((char *)b + 64, 20, "%s", "192.168.1.0/24");
    snprintf((char *)b + 84, 16, "%s", "ASM-0001");
    put32(b, 100, 1u << HB_EFFECT_GPIO_DRIVE);
    put64(b, 104, (long long)s_now - 60);
    put64(b, 112, (long long)s_now + 600);
    put32(b, 120, 0);
    put32(b, 124, key_id);
    *sig_len = HB_TOKEN_MAX_SIG;
    if (hb_crypto_sign(b, HB_TOKEN_HDR_LEN, priv_pem, b + HB_TOKEN_HDR_LEN + 2, sig_len) != HB_OK) return 0;
    put16(b, HB_TOKEN_HDR_LEN, (uint16_t)*sig_len);
    return HB_TOKEN_HDR_LEN + 2 + *sig_len;
}

/* The real signature path, in the shape hb_token_verify wants: the device's own verifier with mbedtls behind it. */
static hb_token_sig_t real_verify(const uint8_t *msg, size_t len, const uint8_t *sig, size_t siglen, uint32_t key_id)
{
    const hb_result_t r = hb_crypto_verify_msg(msg, len, sig, siglen, key_id);
    return (r == HB_OK) ? HB_TOKEN_OK : HB_TOKEN_ERR_SIG;
}

static bool write_file(const char *path, const uint8_t *b, size_t n)
{
    FILE *f = fopen(path, "wb");
    if (!f) return false;
    const bool ok = fwrite(b, 1, n, f) == n;
    fclose(f);
    return ok;
}

int main(void)
{
    printf("test_scope_install_e2e: a real signature, the device's own verifier, a key from the store\n");
    s_now = hb_time_unix();
    /* The card the store's chain scan opens. Its root must exist, or the store reads the device as having no card at
     * all and refuses first use for the wrong reason - which is what the first run of this suite did. A directory of
     * its own, so no other suite's chain decides what this one sees. */
    setenv("HB_CARD_ROOT", CARD_ROOT, 1);
    mkdir(CARD_ROOT, 0755);

    const char *priv = FIXTURE_KEY, *pub = FIXTURE_PUB;
    char *priv_pem = slurp(priv), *pub_pem = slurp(pub);
    if (!priv_pem || !pub_pem) {
        printf("  FAIL the test-only signing key is not readable at %s / %s\n", priv, pub);
        printf("test_scope_install_e2e: %d passed, %d failed\n", s_pass, s_fail + 1);
        return 1;
    }

    /* The store: the key the token names, learned the way the device learns one. The chain scan needs a case id to
     * look under, and reads an absent captures directory as an empty chain - so a card with no captures and a case
     * open is first use, which is the row this suite installs on. */
    hb_config_set_str("case", "ASM-0001");
    hb_config_set_str("trust.pem", "");
    check("the key is offered to the store", hb_trust_offer(KEY_ID, pub_pem, true) == HB_OK);
    const hb_pubkey_t *keys[4];
    const size_t nk = hb_crypto_keys(keys, 4);
    check("and the verifier reads it back out of the store", nk >= 1 && keys[0] && keys[0]->key_id == KEY_ID);

    uint8_t blob[HB_TOKEN_MAX_LEN];
    size_t siglen = 0;
    const size_t n = mint(blob, KEY_ID, priv_pem, &siglen);
    check("a token was minted and signed", n > HB_TOKEN_HDR_LEN + 2 && siglen > 8);

    /* 1. Accepted. */
    const char *path = "/tmp/hb-e2e-token.bin";
    check("the token file was written", write_file(path, blob, n));
    const hb_result_t r = hb_scope_install_token_file(path);
    check("a token signed by a key the store holds installs", r == HB_OK);
    check("and the scope is confirmed", hb_scope_confirmed());
    const hb_scope_t *sc = hb_scope_current();
    check("and the scope carries the token's own target", sc && strcmp(sc->cidr, "192.168.1.0/24") == 0);

    /* A12: the draw asks the scope, the evaluation asks the gate. app_recon's rows called hb_scope_allows for three
     * candidates on every redraw, and that function counts a refusal - so the audit's out-of-scope number was the
     * number of times the page was drawn. The two questions are separate now, and this is the whole difference: one
     * moves the count, the other does not. */
    {
        static const uint8_t in[4] = { 192, 168, 1, 10 };
        static const uint8_t out[4] = { 10, 0, 0, 5 };
        const uint32_t d0 = hb_scope_denied();
        check("the scope answers for an address inside it", hb_scope_contains(in));
        check("and for one outside it", !hb_scope_contains(out));
        check("and neither answer is an attempt", hb_scope_denied() == d0);
        check("the evaluation refuses the one outside", !hb_scope_allows(out));
        check("and the refusal is counted", hb_scope_denied() == d0 + 1);
        check("the evaluation allows the one inside", hb_scope_allows(in));
        check("and an allowed target is not a refusal", hb_scope_denied() == d0 + 1);
    }
    hb_scope_end();

    /* N4: with no confirmed scope the evaluation refuses every candidate and counts none of them. A refusal is a fact
     * about a target inside an authorised scope; with no scope there is nothing for a target to be outside of.
     * app_recon read three of these falses as three refusals and printed "3 of 3 refused" while the Mission page's
     * out-of-scope count stayed at 0 - one press, two surfaces, two numbers. This is the fact it misread, asserted
     * where the counting rule lives. */
    {
        static const uint8_t any[4] = { 192, 168, 1, 10 };
        const uint32_t d1 = hb_scope_denied();
        check("with no scope the evaluation refuses", !hb_scope_allows(any));
        check("and counts no refusal, because there was no scope to be outside of", hb_scope_denied() == d1);
    }

    /* 2. One byte of the signature changed. */
    uint8_t bad[HB_TOKEN_MAX_LEN];
    memcpy(bad, blob, n);
    bad[HB_TOKEN_HDR_LEN + 2 + 4] ^= 0x01u;
    check("the altered token file was written", write_file(path, bad, n));
    check("a token with a changed signature is refused", hb_scope_install_token_file(path) != HB_OK);
    check("and the refusal is the signature, not something upstream of it",
          strcmp(hb_scope_last_refusal(), "signature does not verify") == 0);
    check("and the scope stays unconfirmed", !hb_scope_confirmed());

    /* 2b. One byte of the body changed, signature untouched: the signature covers the bytes it was made over, so a
     * token whose target was edited after signing is the same refusal. This is the check that would pass if the
     * verifier were a stub that only looked at the signature's shape. */
    memcpy(bad, blob, n);
    bad[64] ^= 0x01u;   /* the CIDR, inside the signed range */
    check("the edited-body token file was written", write_file(path, bad, n));
    check("a token whose body was edited after signing is refused", hb_scope_install_token_file(path) != HB_OK);
    check("and that refusal is the signature too", strcmp(hb_scope_last_refusal(), "signature does not verify") == 0);
    check("and the scope stays unconfirmed after the edit", !hb_scope_confirmed());

    /* 2c. The file cut short, in the three places a length field can lie about: before the body is complete, between
     * the body and the signature length, and inside the signature. A verifier that reads a length before it has the
     * bytes is reading past the end of the file it was given, and the first cut is the one a truncated copy of a real
     * token produces - a card write that stopped half way. */
    memcpy(bad, blob, n);
    check("the half-written token file was written", write_file(path, bad, 100));
    check("a token cut inside its body is refused", hb_scope_install_token_file(path) != HB_OK);
    check("and the refusal is the format, not the signature",
          strcmp(hb_scope_last_refusal(), "not a token") == 0);
    check("and the scope stays unconfirmed after the cut", !hb_scope_confirmed());

    memcpy(bad, blob, n);
    check("the token file cut before its signature length was written", write_file(path, bad, HB_TOKEN_HDR_LEN + 1));
    check("a token with no signature length is refused", hb_scope_install_token_file(path) != HB_OK);
    check("and that refusal is the format too", strcmp(hb_scope_last_refusal(), "not a token") == 0);

    memcpy(bad, blob, n);
    check("the token file cut inside its signature was written",
          write_file(path, bad, HB_TOKEN_HDR_LEN + 2 + 10));
    check("a token whose signature is short of its own length is refused",
          hb_scope_install_token_file(path) != HB_OK);
    check("and that refusal is the format as well", strcmp(hb_scope_last_refusal(), "not a token") == 0);

    /* 2d. The body length field changed while the file stays whole: the format's own claim about itself is checked
     * before the signature, so a token that says its body is 121 bytes is not a token at all. */
    memcpy(bad, blob, n);
    bad[6] = (uint8_t)(HB_TOKEN_BODY_LEN + 1);
    check("the token with a lying body length was written", write_file(path, bad, n));
    check("a token whose body length the format does not allow is refused",
          hb_scope_install_token_file(path) != HB_OK);
    check("and the refusal is the format, before the signature is asked",
          strcmp(hb_scope_last_refusal(), "not a token") == 0);

    /* 2e. The same property through hb_token_verify itself, called directly rather than through the file path, so the
     * suite does not depend on the file layer refusing first. What a plant measured, and it is worth writing down
     * because it changes what this case can claim: removing the verifier's first length test (len < HDR + 2) does not
     * move this case, because the exact-length test after the signature length is read refuses the same buffer. The
     * first test is what keeps the four reads before it - magic, version, flags, body length - inside the buffer, and
     * that is a memory-safety property a suite cannot distinguish from the later refusal without reading past an
     * allocation. So this case proves the refusal; the top length test is proved by reading it. */
    check("hb_token_verify refuses a buffer that ends before its signature length field",
          hb_token_verify(blob, HB_TOKEN_HDR_LEN + 1, real_verify, s_now, HB_CLOCK_SNTP, NULL) == HB_TOKEN_ERR_FORMAT);

    /* 3. A key id the store does not hold. */
    size_t siglen2 = 0;
    const size_t n2 = mint(bad, 99u, priv_pem, &siglen2);
    check("a token naming an unknown key was minted", n2 > HB_TOKEN_HDR_LEN + 2);
    check("the unknown-key token file was written", write_file(path, bad, n2));
    check("a token naming a key the store does not hold is refused", hb_scope_install_token_file(path) != HB_OK);
    check("and the scope stays unconfirmed", !hb_scope_confirmed());
    check("and the refusal names the key, not the signature",
          strcmp(hb_scope_last_refusal(), "signed by a key this device does not hold") == 0);

    remove(path);
    {
        char cmd[128];
        snprintf(cmd, sizeof cmd, "rm -rf %s", CARD_ROOT);
        if (system(cmd) != 0) printf("  (cleanup: %s was not removed)\n", CARD_ROOT);
    }
    free(priv_pem); free(pub_pem);
    printf("test_scope_install_e2e: %d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
