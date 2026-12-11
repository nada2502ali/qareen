#include "hb_crypto.h"
#include <stdio.h>
#include "hb_keys.h"
#include <string.h>

#include "mbedtls/pk.h"
#include "mbedtls/sha256.h"
#include "mbedtls/error.h"
#include "mbedtls/entropy.h"
#include "mbedtls/ctr_drbg.h"

// Two signature schemes, on purpose, because the platform forces it:
//  - update manifests are signed ECDSA P-256 over SHA-256 (software, no
//    accelerator on ESP32-S3; the manifest is small and verified once per boot);
//  - the evidence chain head and the boot chain are RSA-PSS SHA-256, which is
//    the only Secure Boot v2 scheme this part has and the only thing the DS
//    peripheral can sign.

hb_result_t hb_sha256(const void *data, size_t len, uint8_t out[HB_SHA256_LEN])
{
    if (!data || !out) return HB_ERR_ARG;
    return mbedtls_sha256((const unsigned char *)data, len, out, 0) == 0 ? HB_OK : HB_ERR_CRYPTO;
}

hb_result_t hb_crypto_file_sha256(const char *path, char out_hex[65])
{
    if (!path || !out_hex) return HB_ERR_ARG;
    FILE *f = fopen(path, "rb");
    if (!f) return HB_ERR_NO_HW;
    mbedtls_sha256_context ctx;
    mbedtls_sha256_init(&ctx);
    int bad = mbedtls_sha256_starts(&ctx, 0) != 0;
    uint8_t buf[512];
    size_t got;
    while (!bad && (got = fread(buf, 1, sizeof buf, f)) > 0)
        if (mbedtls_sha256_update(&ctx, buf, got) != 0) bad = 1;
    if (ferror(f)) bad = 1;
    uint8_t dig[32];
    if (mbedtls_sha256_finish(&ctx, dig) != 0) bad = 1;
    mbedtls_sha256_free(&ctx);
    if (fclose(f) != 0) bad = 1;
    if (bad) { out_hex[0] = 0; return HB_ERR_CARD_READ; }
    for (int i = 0; i < 32; i++) snprintf(out_hex + i * 2, 3, "%02x", dig[i]);
    return HB_OK;
}

static const hb_pubkey_t *find_manifest_key(uint32_t key_id)
{
    const hb_pubkey_t *keys[8];
    size_t n = hb_crypto_keys(keys, 8);
    for (size_t i = 0; i < n; i++)
        if (keys[i]->key_id == key_id) return keys[i];
    return NULL;
}

#ifndef HB_HOST_BUILD
#ifdef HB_KEY_MANIFEST_DEV_PEM
#error "a development key is compiled into the device build; see hb_keys.h"
#endif
#endif

static hb_key_source_fn s_key_source;

void hb_crypto_set_key_source(hb_key_source_fn fn) { s_key_source = fn; }

size_t hb_crypto_keys(const hb_pubkey_t **out, size_t max)
{
    static hb_pubkey_t from_store;   /* the PEM itself lives in the trust store */
    size_t n = 0;
    /* C01: the trusted key first, when a trust store is in the build and has one. On a device
     * with no store this is the whole answer and it is empty, which is the behaviour the shipped
     * firmware had: refuse rather than trust a key from the tree. */
    if (s_key_source && out && max) {
        uint32_t id = 0;
        const char *pem = s_key_source(&id);
        if (pem && pem[0]) {
            from_store.key_id = id;
            from_store.pem = pem;
            out[n++] = &from_store;
        }
    }
#if defined(HB_HOST_BUILD) && !defined(HB_KEY_STORE_ONLY)
    static const hb_pubkey_t keys[] = {
        { .key_id = HB_KEY_MANIFEST_DEV, .pem = HB_KEY_MANIFEST_DEV_PEM },
    };
    for (size_t i = 0; i < sizeof(keys) / sizeof(keys[0]) && n < max; i++) out[n++] = &keys[i];
#else
    /* Q408 closed: HB_KEY_STORE_ONLY compiles the development key out of a host build, so a suite built with it can only
     * verify against a key the trust store produced. Without it, a suite that signs with the dev key and then
     * verifies proves the dev key works and says nothing about the store - which is what the host build was doing.
     * The device build has no dev key at all: HB_KEY_MANIFEST_DEV_PEM is an #error there. */
    (void)max;
#endif
    return n;
}

size_t hb_crypto_evidence_keys(const hb_rsa_pubkey_t **out, size_t max)
{
#ifdef HB_HOST_BUILD
    static const hb_rsa_pubkey_t keys[] = {
        { .key_id = HB_KEY_EVIDENCE_DEV, .pem = HB_KEY_EVIDENCE_DEV_PEM },
    };
    size_t n = sizeof(keys) / sizeof(keys[0]);
    if (n > max) n = max;
    for (size_t i = 0; i < n; i++) out[i] = &keys[i];
    return n;
#else
    (void)out; (void)max;
    return 0;
#endif
}

static const hb_rsa_pubkey_t *find_evidence_key(uint32_t key_id)
{
    const hb_rsa_pubkey_t *keys[8];
    size_t n = hb_crypto_evidence_keys(keys, 8);
    for (size_t i = 0; i < n; i++)
        if (keys[i]->key_id == key_id) return keys[i];
    return NULL;
}

typedef struct {
    mbedtls_entropy_context entropy;
    mbedtls_ctr_drbg_context drbg;
    bool ok;
} hb_rng_t;

static void rng_start(hb_rng_t *r)
{
    mbedtls_entropy_init(&r->entropy);
    mbedtls_ctr_drbg_init(&r->drbg);
    r->ok = mbedtls_ctr_drbg_seed(&r->drbg, mbedtls_entropy_func, &r->entropy,
                                  (const unsigned char *)"hb-sign", 7) == 0;
}

static void rng_stop(hb_rng_t *r)
{
    mbedtls_ctr_drbg_free(&r->drbg);
    mbedtls_entropy_free(&r->entropy);
}

static hb_result_t parse_pub(const char *pem, mbedtls_pk_context *pk)
{
    int rc = mbedtls_pk_parse_public_key(pk, (const unsigned char *)pem, strlen(pem) + 1);
    return rc == 0 ? HB_OK : HB_ERR_CRYPTO;
}

hb_result_t hb_crypto_verify_msg(const void *msg, size_t len,
                                 const uint8_t *sig, size_t siglen, uint32_t key_id)
{
    if (!msg || !sig || siglen == 0) return HB_ERR_ARG;
    const hb_pubkey_t *k = find_manifest_key(key_id);
    if (!k) return HB_ERR_MANIFEST_KEY;

    uint8_t hash[HB_SHA256_LEN];
    if (hb_sha256(msg, len, hash) != HB_OK) return HB_ERR_CRYPTO;

    mbedtls_pk_context pk;
    mbedtls_pk_init(&pk);
    hb_result_t r = parse_pub(k->pem, &pk);
    if (r == HB_OK) {
        int rc = mbedtls_pk_verify_ext(MBEDTLS_PK_ECDSA, NULL, &pk, MBEDTLS_MD_SHA256,
                                       hash, 0, sig, siglen);
        r = (rc == 0) ? HB_OK : HB_ERR_MANIFEST_SIG;
    }
    mbedtls_pk_free(&pk);
    return r;
}

hb_result_t hb_manifest_verify(const uint8_t *manifest, size_t mlen,
                               const uint8_t *sig, size_t siglen, uint32_t key_id)
{
    return hb_crypto_verify_msg(manifest, mlen, sig, siglen, key_id);
}

hb_result_t hb_evidence_head_verify(const uint8_t head[HB_SHA256_LEN],
                                    const uint8_t *sig, size_t siglen, uint32_t key_id)
{
    if (!head || !sig || siglen == 0) return HB_ERR_ARG;
    const hb_rsa_pubkey_t *k = find_evidence_key(key_id);
    if (!k) return HB_ERR_MANIFEST_KEY;

    // The signature covers SHA-256(head): the DS peripheral signs a padded hash,
    // not arbitrary-length data, so the same rule applies in software.
    uint8_t digest[HB_SHA256_LEN];
    if (hb_sha256(head, HB_SHA256_LEN, digest) != HB_OK) return HB_ERR_CRYPTO;

    mbedtls_pk_context pk;
    mbedtls_pk_init(&pk);
    hb_result_t r = parse_pub(k->pem, &pk);
    if (r == HB_OK) {
        mbedtls_pk_rsassa_pss_options pss = {
            .mgf1_hash_id = MBEDTLS_MD_SHA256,
            .expected_salt_len = MBEDTLS_RSA_SALT_LEN_ANY,
        };
        int rc = mbedtls_pk_verify_ext(MBEDTLS_PK_RSASSA_PSS, &pss, &pk, MBEDTLS_MD_SHA256,
                                       digest, HB_SHA256_LEN, sig, siglen);
        r = (rc == 0) ? HB_OK : HB_ERR_MANIFEST_SIG;
    }
    mbedtls_pk_free(&pk);
    return r;
}

hb_result_t hb_crypto_sign(const void *msg, size_t len, const char *priv_pem,
                           uint8_t *sig, size_t *siglen)
{
    if (!msg || !priv_pem || !sig || !siglen) return HB_ERR_ARG;
    uint8_t hash[HB_SHA256_LEN];
    if (hb_sha256(msg, len, hash) != HB_OK) return HB_ERR_CRYPTO;

    mbedtls_pk_context pk;
    mbedtls_pk_init(&pk);
    if (mbedtls_pk_parse_key(&pk, (const unsigned char *)priv_pem, strlen(priv_pem) + 1,
                             NULL, 0, NULL, NULL) != 0) {
        /* Q764: this and the sign failure below both returned HB_ERR_CRYPTO, so a caller could not tell a key it could
         * not read from a signature it could not make - and the first signature this project ever made failed with
         * "crypto backend failure" and no way to say which half. The log line is the difference; the return code stays
         * as it was so no caller changes behaviour because a message got better. */
#ifdef HB_HOST_BUILD
        fprintf(stderr, "crypto: the private key could not be parsed\n");
#endif
        mbedtls_pk_free(&pk);
        return HB_ERR_CRYPTO_KEY;
    }
    hb_rng_t rng;
    rng_start(&rng);
    int rc = -1;
    if (rng.ok)
        rc = mbedtls_pk_sign(&pk, MBEDTLS_MD_SHA256, hash, HB_SHA256_LEN, sig, *siglen, siglen,
                             mbedtls_ctr_drbg_random, &rng.drbg);
    const bool rng_ok = rng.ok;
    rng_stop(&rng);
    mbedtls_pk_free(&pk);
#ifdef HB_HOST_BUILD
    if (rc != 0) fprintf(stderr, "crypto: the signature could not be made (rng %s)\n", rng_ok ? "seeded" : "did not seed");
#endif
    if (!rng_ok) return HB_ERR_CRYPTO_RNG;
    return rc == 0 ? HB_OK : HB_ERR_CRYPTO_SIGN;
}

hb_result_t hb_crypto_sign_rsa(const void *msg, size_t len, const char *priv_pem,
                               uint8_t *sig, size_t *siglen)
{
    if (!msg || !priv_pem || !sig || !siglen) return HB_ERR_ARG;
    uint8_t hash[HB_SHA256_LEN];
    if (hb_sha256(msg, len, hash) != HB_OK) return HB_ERR_CRYPTO;

    mbedtls_pk_context pk;
    mbedtls_pk_init(&pk);
    if (mbedtls_pk_parse_key(&pk, (const unsigned char *)priv_pem, strlen(priv_pem) + 1,
                             NULL, 0, NULL, NULL) != 0) {
        mbedtls_pk_free(&pk);
        return HB_ERR_CRYPTO_KEY;
    }
    hb_rng_t rng;
    rng_start(&rng);
    int rc = -1;
    if (rng.ok)
        rc = mbedtls_pk_sign_ext(MBEDTLS_PK_RSASSA_PSS, &pk, MBEDTLS_MD_SHA256, hash, HB_SHA256_LEN,
                                 sig, *siglen, siglen, mbedtls_ctr_drbg_random, &rng.drbg);
    const bool rng_ok = rng.ok;
    rng_stop(&rng);
    mbedtls_pk_free(&pk);
    if (!rng_ok) return HB_ERR_CRYPTO_RNG;
    return rc == 0 ? HB_OK : HB_ERR_CRYPTO_SIGN;
}

const char *hb_crypto_strerror(hb_result_t r)
{
    switch ((int)r) {
    case HB_OK: return "ok";
    case HB_ERR_MANIFEST_FORMAT: return "manifest is not in canonical form";
    case HB_ERR_MANIFEST_TARGET: return "manifest names a different board";
    case HB_ERR_MANIFEST_SIG: return "signature does not verify";
    case HB_ERR_MANIFEST_KEY: return "manifest names an unknown key id";
    case HB_ERR_MANIFEST_DOWNGRADE: return "manifest is older than what this device runs";
    case HB_ERR_IMAGE_HASH: return "image hash does not match the manifest";
    case HB_ERR_CHAIN_BROKEN: return "evidence chain does not link";
    case HB_ERR_CHAIN_ORDER: return "evidence chain records are out of order";
    case HB_ERR_CRYPTO: return "crypto backend failure";
    case HB_ERR_CRYPTO_KEY: return "the private key could not be parsed";
    case HB_ERR_CRYPTO_SIGN: return "the signature could not be made";
    case HB_ERR_CRYPTO_RNG: return "the random source did not start";
    default: return "unexpected failure";
    }
}
