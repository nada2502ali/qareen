#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "hb_types.h"
#include "hb_manifest.h"
/* The refusal codes for this family are in hb_types.h with every other code (Q202 closed): one
 * namespace, so a name table is complete and a collision is visible in one place. */

// Specific refusals. A verifier that fails with a generic error is a verifier
// nobody can debug, so each refusal has its own code.

/* How many signature bytes the key a manifest names can produce. A signature file
 * was read to whatever length it held and handed to the verifier with no check that
 * the length could belong to that key at all, so a truncated or swapped signature
 * was judged as a wrong signature rather than as an unreadable file (Q92).
 * ECDSA P-256 in DER is at most 72 bytes; RSA-3072 is 384. */
static inline size_t hb_crypto_sig_len_for_key(uint32_t key_id)
{
    if (key_id == 1u) return 72;    // HB_KEY_MANIFEST_DEV: ECDSA P-256, DER
    if (key_id == 2u) return 384;   // HB_KEY_EVIDENCE_DEV: RSA-3072
    return 0;                       // unknown key: no length to expect
}
/* An artifact is on the card that no index line names. Its own code because it is its own
 * fact: the records that are named all verified, and something else is lying there. */
/* Q198 closed: these four were -28, -29, -30 and -31, and -28/-30/-31 were already taken by
 * HB_ERR_CRYPTO, HB_ERR_CAP_FORMAT and HB_ERR_CAP_HASH. "These bytes are not what they claim"
 * and "this record already exists" were the same integer. They are -40..-43 now, and
 * host/tests/check_codes.py fails the test gate if any two HB_ERR_* values ever collide
 * again. */
/* The records agree with each other and no signed head checkpoint says the device
 * produced them: consistency, not authenticity. Its own code because "ok" would be a
 * claim this device cannot make (Q132). */
/* A consistent, signed case that is SHORTER than the last count this device recorded:
 * records after the cut are gone and the rollback is visible (Q134). */
/* The exact bytes are already recorded. Separate from HB_OK because a caller that treats
 * HB_OK as permission must be able to tell "I wrote your record" from "your record already
 * existed" - the authorisation path refuses the launch on anything but success, and a
 * duplicate that returns HB_OK handed it permission with no record of its own (Q191). */

#define HB_SHA256_LEN 32

typedef struct {
    uint32_t key_id;
    const char *pem;   // P-256 public key, SubjectPublicKeyInfo PEM
} hb_pubkey_t;

hb_result_t hb_sha256(const void *data, size_t len, uint8_t out[HB_SHA256_LEN]);

/* Q378 closed: the digest of a file, as lowercase hex, or a refusal. It exists because the inbox upload computed its digest
 * in a conditional: a hash start that failed left the record claiming a card write, proved, with an empty digest and
 * nothing saying the digest was missing - which defeats the reason the digest is there, a recipient comparing the
 * token on the card with the token the station issued. One function, one answer, so the caller has no branch in which
 * a record is made without a digest. A read that fails is HB_ERR_CARD_READ, not a digest of the bytes that arrived. */
hb_result_t hb_crypto_file_sha256(const char *path, char out_hex[65]);

// ECDSA P-256 over SHA-256 of msg, against the public key named by key_id. The
// manifest check and the scope token both go through here: one signature path,
// because a second one is a second thing to get wrong.
hb_result_t hb_crypto_verify_msg(const void *msg, size_t len,
                                 const uint8_t *sig, size_t siglen, uint32_t key_id);

// Verify a signature over the manifest bytes with the key named by key_id.
// HB_ERR_MANIFEST_KEY when the key set has no such id, HB_ERR_MANIFEST_SIG when
// the signature does not verify.
hb_result_t hb_manifest_verify(const uint8_t *manifest, size_t mlen,
                              const uint8_t *sig, size_t siglen, uint32_t key_id);

// Sign with a P-256 private key. Used by the host signing and provisioning
// tools; the device only ever verifies.
hb_result_t hb_crypto_sign(const void *msg, size_t len, const char *priv_pem,
                           uint8_t *sig, size_t *siglen);

// RSA-PSS SHA-256 signing, used by the evidence head on the host and by the
// provisioning station. On the device the DS peripheral does this with a key the
// firmware cannot read.
hb_result_t hb_crypto_sign_rsa(const void *msg, size_t len, const char *priv_pem,
                               uint8_t *sig, size_t *siglen);

// Human-readable name for each refusal code.
const char *hb_crypto_strerror(hb_result_t r);

typedef struct {
    uint32_t key_id;
    const char *pem;   // RSA-3072 public key, SubjectPublicKeyInfo PEM
} hb_rsa_pubkey_t;

// Evidence chain head and boot chain: RSA-PSS SHA-256, because that is the only
// Secure Boot v2 scheme on ESP32-S3 and the only thing the DS peripheral signs.
hb_result_t hb_evidence_head_verify(const uint8_t head[HB_SHA256_LEN],
                                    const uint8_t *sig, size_t siglen, uint32_t key_id);
size_t hb_crypto_evidence_keys(const hb_rsa_pubkey_t **out, size_t max);

// The compiled-in key set. Rotation adds a key_id; it never removes the old one
// while images signed with it may still be in the field.
size_t hb_crypto_keys(const hb_pubkey_t **out, size_t max);

/* C01: where the trusted key comes from. The trust store sets this when it has one, and every
 * verifier that already asked hb_crypto_keys() starts reading the store without being changed -
 * which is the point: the verifiers were never wrong, they had no key. One seam, set by the one
 * module that decides what this device trusts, instead of a dependency from this file into the
 * store (and a source edit in every suite that links it). */
typedef const char *(*hb_key_source_fn)(uint32_t *key_id);
void hb_crypto_set_key_source(hb_key_source_fn fn);
