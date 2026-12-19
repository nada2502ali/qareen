// deps: ../../components/qareen/src/core/hb_trust.c ../../components/qareen/src/core/hb_crypto.c ../../components/qareen/src/core/hb_token.c ../tests/stub_hal.c ../tests/stub_log.c
// defines: -DHB_KEY_STORE_ONLY
// libs: mbedcrypto
// Q408 closed: the two-file ceremony, measured end to end in a build that has no development key.
//
// Two files arrive on the card - token.qrt and trust.pem - the person confirms the key, the store lands TRUSTED, and
// from then on the only key this build can verify against is the one the store produced. The suite walks that path
// and then hands the token to the same three-valued verifier the device uses, with the store as its key source:
//   1. the store starts unprovisioned and offers no key;
//   2. the offer is refused while unconfirmed, and lands TRUSTED when it is confirmed;
//   3. hb_crypto_keys() answers with the store's key and its id;
//   4. a token signed by that key verifies, and one naming a key the store does not hold is refused as unknown;
//   5. the verified token covers the effect it names, on a target inside the scope it names.
//
// The token is a session-cap (monotonic_only) token, because a wall-window token needs SNTP (hb_token.c) and this
// host has no network. That keeps the clock path out of the proof instead of faking an SNTP answer and calling the
// result a measurement.
//
// What this does not prove: that a key provisioned by the station on a real board, through the real card, verifies
// there. That is a question for hardware and stays one.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "hb_trust.h"
#include "hb_crypto.h"
#include "hb_token.h"
#include "hb_keys.h"
#include "hb_hal.h"
#include "hb_config.h"

static int checks, fails;

/* The store records its own chain entries through the evidence writer. That writer is a device path with a real card
 * behind it and is covered by test_evidence.c; here the store's card side is a fixture, so the record it writes is a
 * fixture too and the ceremony is what this suite is about. */
hb_result_t hb_evidence_write(const char *f, const void *d, size_t l, const char *s, char *o, size_t on)
{
    (void)f; (void)d; (void)l; (void)s;
    if (o && on) snprintf(o, on, "%s", "ceremony-fixture");
    return HB_OK;
}

/* The first trust offer asks whether a case exists and opens one when it does not. This suite does not link the
 * evidence module, so it answers both, in the shape the harness answers them: a device that has a case. */
const char *hb_evidence_case(void) { return "CASE-0001"; }
hb_result_t hb_evidence_case_new(const char *name) { (void)name; return HB_OK; }

static void check(const char *what, bool ok)
{
    checks++;
    if (!ok) { fails++; printf("FAIL %s\n", what); }
}

static char *slurp(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *buf = malloc((size_t)n + 1);
    if (!buf || fread(buf, 1, (size_t)n, f) != (size_t)n) { free(buf); fclose(f); return NULL; }
    buf[n] = 0;
    fclose(f);
    return buf;
}

static void put16(uint8_t *b, size_t at, uint16_t v) { b[at] = (uint8_t)(v & 0xff); b[at + 1] = (uint8_t)(v >> 8); }
static void put32(uint8_t *b, size_t at, uint32_t v) { for (int i = 0; i < 4; i++) b[at + i] = (uint8_t)((v >> (8 * i)) & 0xff); }
static void put64(uint8_t *b, size_t at, long long v) { for (int i = 0; i < 8; i++) b[at + i] = (uint8_t)(((unsigned long long)v >> (8 * i)) & 0xff); }

/* The device's verifier, written here the way hb_scope.c's dev_verify writes it: one call into the crypto layer,
 * which asks hb_crypto_keys(). In this build that list can only hold the store's key. */
static hb_token_sig_t store_verify(const uint8_t *msg, size_t len, const uint8_t *sig, size_t siglen, uint32_t key_id)
{
    const hb_result_t r = hb_crypto_verify_msg(msg, len, sig, siglen, key_id);
    if (r == HB_OK) return HB_TOKEN_SIG_OK;
    if (r == HB_ERR_MANIFEST_KEY) return HB_TOKEN_SIG_KEY_UNKNOWN;
    return HB_TOKEN_SIG_BAD;
}

/* The token file the ceremony installs: the operator's mint writes this layout, and the device reads it. */
static size_t mint(uint8_t *b, const char *priv_pem, uint32_t key_id, const char *cidr, uint32_t effects,
                   uint32_t session_cap_s)
{
    memset(b, 0, HB_TOKEN_MAX_LEN);
    memcpy(b, HB_TOKEN_MAGIC, 4);
    b[4] = HB_TOKEN_VERSION;
    b[5] = HB_TOKEN_FLAG_MONOTONIC_ONLY;
    put16(b, 6, HB_TOKEN_BODY_LEN);
    for (int i = 0; i < 8; i++) b[8 + i] = (uint8_t)(0x2a >> (8 * i));
    snprintf((char *)b + 16, 25, "ceremony operator");
    snprintf((char *)b + 40, 25, "ceremony scope");
    snprintf((char *)b + 64, 21, "%s", cidr);
    snprintf((char *)b + 84, 17, "CEREMONY");
    put32(b, 100, effects);
    put64(b, 104, 0);
    put64(b, 112, 0);
    put32(b, 120, session_cap_s);
    put32(b, 124, key_id);
    uint8_t sig[HB_TOKEN_MAX_SIG];
    size_t sl = sizeof sig;
    if (hb_crypto_sign(b, HB_TOKEN_HDR_LEN, priv_pem, sig, &sl) != HB_OK) return 0;
    put16(b, 128, (uint16_t)sl);
    memcpy(b + 130, sig, sl);
    return HB_TOKEN_HDR_LEN + 2 + sl;
}

int main(void)
{
    char root[] = "/tmp/hb-ceremony-XXXXXX";
    if (!mkdtemp(root)) { printf("FAIL no temp root\n"); return 1; }
    char inbox[128], tpem[160], tqrt[160];
    snprintf(inbox, sizeof inbox, "%s/inbox", root);
    snprintf(tpem, sizeof tpem, "%s/trust.pem", inbox);
    snprintf(tqrt, sizeof tqrt, "%s/token.qrt", inbox);
    char cases[128];
    snprintf(cases, sizeof cases, "%s/cases", root);
    mkdir(inbox, 0777);
    mkdir(cases, 0777);
    setenv("HB_CARD_ROOT", root, 1);
    /* The store reads the chain of the case this device is in, so the case is named before the init that reads it:
     * with no case the chain cannot be read and the store answers NO_CARD, which is the state a device that has
     * never begun a case is in. */
    hb_config_set_str("case", "CEREMONY-1");
    hb_trust_init();

    char *pub = slurp("../tests/fixtures/test-only-manifest-signing.pub.pem");
    char *priv = slurp("../tests/fixtures/test-only-manifest-signing.key.pem");
    check("the fixtures' key pair is readable", pub && priv);
    if (!pub || !priv) { printf("test_ceremony: %d checks, %d failed\n", checks, fails); return 1; }

    /* 1. Nothing trusted yet, and no key to verify against. */
    check("the device starts this row unprovisioned", hb_trust_state() == HB_TRUST_UNPROVISIONED);
    const hb_pubkey_t *keys[8];
    check("with no store there is no key at all", hb_crypto_keys(keys, 8) == 0);

    /* The two files on the card, written the way a person's copy puts them there. */
    FILE *f = fopen(tpem, "wb");
    const bool wrote_pem = f && fwrite(pub, 1, strlen(pub), f) == strlen(pub);
    if (f) fclose(f);
    check("trust.pem is on the card", wrote_pem);
    uint8_t blob[HB_TOKEN_MAX_LEN];
    const size_t blen = mint(blob, priv, HB_KEY_MANIFEST_DEV, "192.0.2.0/24", 1u << HB_EFFECT_GPIO_DRIVE, 120);
    check("the token is minted and signed", blen > 0);
    f = fopen(tqrt, "wb");
    const bool wrote_tok = f && fwrite(blob, 1, blen, f) == blen;
    if (f) fclose(f);
    check("token.qrt is on the card", wrote_tok);

    /* 2. The offer: refused while unconfirmed, TRUSTED when the person confirms. */
    check("an unconfirmed offer does not trust the key",
          hb_trust_offer(HB_KEY_MANIFEST_DEV, pub, false) != HB_OK || hb_trust_state() != HB_TRUST_TRUSTED);
    const hb_result_t offered = hb_trust_offer(HB_KEY_MANIFEST_DEV, pub, true);
    check("a confirmed offer lands the store TRUSTED", offered == HB_OK && hb_trust_state() == HB_TRUST_TRUSTED);

    /* 3. The key the store now answers with is the one the ceremony put there. */
    const size_t n = hb_crypto_keys(keys, 8);
    check("exactly one key, and it is the store's", n == 1 && keys[0]->key_id == HB_KEY_MANIFEST_DEV);
    check("and it is the PEM the card holds", n == 1 && strcmp(keys[0]->pem, pub) == 0);

    /* 4. The token verifies through the store, and a token naming another key is unknown. */
    hb_token_t t;
    const hb_token_status_t st = hb_token_verify(blob, blen, store_verify, -1, HB_CLOCK_MONOTONIC, &t);
    check("the token verifies against the store's key", st == HB_TOKEN_OK);
    uint8_t other[HB_TOKEN_MAX_LEN];
    const size_t olen = mint(other, priv, HB_KEY_MANIFEST_DEV + 41, "192.0.2.0/24", 1u << HB_EFFECT_GPIO_DRIVE, 120);
    check("a token naming a key the store does not hold is refused as unknown",
          olen > 0 && hb_token_verify(other, olen, store_verify, -1, HB_CLOCK_MONOTONIC, NULL)
                      == HB_TOKEN_ERR_KEY);

    /* 5. What the ceremony granted is what the token covers. */
    uint32_t net = 0, mask = 0;
    check("the scope parses", hb_token_parse_cidr("192.0.2.0/24", &net, &mask) == HB_OK);
    /* Inside the token's scope, built from what the parser produced rather than from a literal this file would be
     * guessing at: the address's low octet is the top byte of the parsed network, so the host is 5 there. */
    const uint32_t target = net | (5u << 24);
    const hb_token_status_t cov = hb_token_covers(&t, HB_EFFECT_GPIO_DRIVE, target, -1, HB_CLOCK_MONOTONIC);
    if (cov != HB_TOKEN_OK) printf("  (covers said %s)\n", hb_token_status_name(cov));
    check("the verified token covers the effect on a target in its scope", st == HB_TOKEN_OK && cov == HB_TOKEN_OK);
    const uint32_t outside = net | (1u << 16);   /* the next /24 along, outside the token's scope */
    check("and does not cover a target outside it",
          st == HB_TOKEN_OK && hb_token_covers(&t, HB_EFFECT_GPIO_DRIVE, outside, -1, HB_CLOCK_MONOTONIC) != HB_TOKEN_OK);

    free(pub);
    free(priv);
    printf("test_ceremony: %d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
