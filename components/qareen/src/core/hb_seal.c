#include "hb_seal.h"
#include <string.h>
#include "hb_seal_key.h"
#include "mbedtls/gcm.h"
#include "mbedtls/sha256.h"
#include "mbedtls/ctr_drbg.h"
#include "mbedtls/entropy.h"

const char *hb_seal_result_name(hb_seal_result_t r)
{
    switch (r) {
    case HB_SEAL_OK: return "sealed";
    case HB_SEAL_ERR_MAGIC: return "not a container, or a version this build does not read";
    case HB_SEAL_ERR_LENGTH: return "the header's length and the bytes present disagree";
    case HB_SEAL_ERR_KEY: return "no key for that id on this device";
    case HB_SEAL_ERR_TAG: return "the tag failed: the payload or an authenticated header field was changed";
    case HB_SEAL_ERR_DIGEST: return "the tag passed and the plaintext does not hash to the header's digest";
    }
    return "unknown";
}

size_t hb_seal_size(size_t len) { return HB_SEAL_HEADER_LEN + HB_SEAL_NONCE_LEN + len + HB_SEAL_TAG_LEN; }
size_t hb_seal_plain_size(size_t sealed_len)
{
    const size_t fixed = HB_SEAL_HEADER_LEN + HB_SEAL_NONCE_LEN + HB_SEAL_TAG_LEN;
    return sealed_len > fixed ? sealed_len - fixed : 0;
}

/* ---- the key ----
 *
 * The shipping key is the eFuse HMAC key (purpose 8). The device path asks hb_seal_key_read() for it (hb_efuse_key.c)
 * and seals nothing when that refuses; without a test key the host build takes the same path.
 *
 * The test key exists only when HB_SEAL_TEST_KEY is defined, which the host build does and the device build must
 * not. It is a compile-time choice rather than a runtime branch on purpose: a runtime flag that selects a test key
 * is one bad merge from being the shipping path, and check_seal_key.py refuses a device build that can reach it.
 */
#if defined(HB_SEAL_TEST_KEY)
static const uint8_t s_test_key[HB_SEAL_KEY_LEN] = {
    0x5e, 0xa1, 0x7c, 0x02, 0x9d, 0x44, 0x13, 0xbe, 0x61, 0x8f, 0x2a, 0x77, 0xc0, 0x39, 0x8e, 0x55,
    0x1b, 0x64, 0xd2, 0x0a, 0xf7, 0x31, 0x98, 0x4c, 0x27, 0xab, 0x03, 0x6d, 0xe5, 0x82, 0x19, 0x7a,
};
#endif

static hb_seal_result_t key_for(uint32_t key_id, uint8_t out[HB_SEAL_KEY_LEN])
{
#if defined(HB_SEAL_TEST_KEY)
    /* The test key answers one id, so a container sealed under a different id is refused rather than opened with a
     * key that was never meant for it. */
    if (key_id != 1u) return HB_SEAL_ERR_KEY;
    memcpy(out, s_test_key, HB_SEAL_KEY_LEN);
    return HB_SEAL_OK;
#else
    /* The device path: hb_efuse_key.c reads the eFuse HMAC key and refuses by name when there is none. The container
     * reports one refusal - there is no key - and hb_seal_key_result_name() carries which kind it was. */
    return hb_seal_key_read(key_id, out) == HB_SEAL_KEY_OK ? HB_SEAL_OK : HB_SEAL_ERR_KEY;
#endif
}

static void put_u32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v;
}
static uint32_t get_u32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

/* The AAD is the whole header: magic, version, key id, length and the plaintext digest. Every field an attacker
 * would move is inside the tag, so a changed digest, key id or length fails the tag itself and never reaches the
 * digest comparison below. That comparison is kept as a writer-bug detector, not a security boundary: the tag covers
 * the digest, so an outsider cannot make it fire, and no test can reach it from outside either. */
static void aad_of(const uint8_t *hdr, uint8_t aad[HB_SEAL_HEADER_LEN])
{
    memcpy(aad, hdr, HB_SEAL_HEADER_LEN);
}

static bool random_nonce(uint8_t out[HB_SEAL_NONCE_LEN])
{
    mbedtls_entropy_context ent;
    mbedtls_ctr_drbg_context drbg;
    bool ok = false;
    mbedtls_entropy_init(&ent);
    mbedtls_ctr_drbg_init(&drbg);
    if (mbedtls_ctr_drbg_seed(&drbg, mbedtls_entropy_func, &ent, (const unsigned char *)"hb_seal", 7) == 0 &&
        mbedtls_ctr_drbg_random(&drbg, out, HB_SEAL_NONCE_LEN) == 0)
        ok = true;
    mbedtls_ctr_drbg_free(&drbg);
    mbedtls_entropy_free(&ent);
    return ok;
}

bool hb_seal_key_present(uint32_t key_id)
{
    uint8_t k[HB_SEAL_KEY_LEN];
    return key_for(key_id, k) == HB_SEAL_OK;
}

hb_seal_result_t hb_seal(uint32_t key_id, const uint8_t *plain, size_t len, uint8_t *out, size_t out_cap)
{
    if (!out || (!plain && len)) return HB_SEAL_ERR_LENGTH;
    if (out_cap < hb_seal_size(len)) return HB_SEAL_ERR_LENGTH;
    uint8_t key[HB_SEAL_KEY_LEN];
    const hb_seal_result_t k = key_for(key_id, key);
    if (k != HB_SEAL_OK) return k;

    uint8_t *hdr = out;
    memcpy(hdr, HB_SEAL_MAGIC, 4);
    hdr[4] = (uint8_t)HB_SEAL_VERSION;
    hdr[5] = hdr[6] = hdr[7] = 0;
    put_u32(hdr + 8, key_id);
    put_u32(hdr + 12, (uint32_t)len);
    if (mbedtls_sha256(plain, len, hdr + 16, 0) != 0) return HB_SEAL_ERR_DIGEST;

    uint8_t *nonce = out + HB_SEAL_HEADER_LEN;
    if (!random_nonce(nonce)) return HB_SEAL_ERR_LENGTH;
    uint8_t *ct = nonce + HB_SEAL_NONCE_LEN;
    uint8_t *tag = ct + len;

    uint8_t aad[HB_SEAL_HEADER_LEN];
    aad_of(hdr, aad);
    mbedtls_gcm_context g;
    mbedtls_gcm_init(&g);
    hb_seal_result_t r = HB_SEAL_ERR_TAG;
    if (mbedtls_gcm_setkey(&g, MBEDTLS_CIPHER_ID_AES, key, HB_SEAL_KEY_LEN * 8) == 0 &&
        mbedtls_gcm_crypt_and_tag(&g, MBEDTLS_GCM_ENCRYPT, len, nonce, HB_SEAL_NONCE_LEN, aad, sizeof aad,
                                  plain, ct, HB_SEAL_TAG_LEN, tag) == 0)
        r = HB_SEAL_OK;
    mbedtls_gcm_free(&g);
    memset(key, 0, sizeof key);
    return r;
}

hb_seal_result_t hb_seal_open(const uint8_t *sealed, size_t sealed_len, uint8_t *plain, size_t plain_cap,
                              size_t *plain_len, uint32_t *key_id_out)
{
    if (!sealed || !plain || !plain_len) return HB_SEAL_ERR_LENGTH;
    *plain_len = 0;
    if (sealed_len < HB_SEAL_HEADER_LEN + HB_SEAL_NONCE_LEN + HB_SEAL_TAG_LEN) return HB_SEAL_ERR_LENGTH;
    const uint8_t *hdr = sealed;
    if (memcmp(hdr, HB_SEAL_MAGIC, 4) != 0 || hdr[4] != (uint8_t)HB_SEAL_VERSION) return HB_SEAL_ERR_MAGIC;
    const uint32_t key_id = get_u32(hdr + 8);
    const uint32_t len = get_u32(hdr + 12);
    /* The length is checked against the bytes actually present before any crypto: a header whose length disagrees
     * with the file is its own failure, so a tampered header is never reported as a tampered payload. */
    if (hb_seal_size(len) != sealed_len) return HB_SEAL_ERR_LENGTH;
    if (plain_cap < len) return HB_SEAL_ERR_LENGTH;

    uint8_t key[HB_SEAL_KEY_LEN];
    const hb_seal_result_t k = key_for(key_id, key);
    if (k != HB_SEAL_OK) return k;

    const uint8_t *nonce = sealed + HB_SEAL_HEADER_LEN;
    const uint8_t *ct = nonce + HB_SEAL_NONCE_LEN;
    const uint8_t *tag = ct + len;
    uint8_t aad[HB_SEAL_HEADER_LEN];
    aad_of(hdr, aad);
    mbedtls_gcm_context g;
    mbedtls_gcm_init(&g);
    hb_seal_result_t r = HB_SEAL_ERR_TAG;
    if (mbedtls_gcm_setkey(&g, MBEDTLS_CIPHER_ID_AES, key, HB_SEAL_KEY_LEN * 8) == 0 &&
        mbedtls_gcm_auth_decrypt(&g, len, nonce, HB_SEAL_NONCE_LEN, aad, sizeof aad, tag, HB_SEAL_TAG_LEN,
                                 ct, plain) == 0) {
        /* The tag passed, so these bytes are the ones the writer sealed; the digest is the writer's own check. */
        uint8_t digest[HB_SEAL_DIGEST_LEN];
        r = (mbedtls_sha256(plain, len, digest, 0) == 0 && memcmp(digest, hdr + 16, HB_SEAL_DIGEST_LEN) == 0)
                ? HB_SEAL_OK : HB_SEAL_ERR_DIGEST;
    }
    mbedtls_gcm_free(&g);
    memset(key, 0, sizeof key);
    if (r != HB_SEAL_OK) { memset(plain, 0, len); return r; }
    *plain_len = len;
    if (key_id_out) *key_id_out = key_id;
    return HB_SEAL_OK;
}
