#pragma once
/* D134: the sealed container. One file per artefact: a plaintext header a client can read without a key, then the
 * payload sealed with AES-GCM.
 *
 * The header is authenticated as well as readable. aad_of() covers all 48 bytes of it - magic, version, key id,
 * length, nonce and digest - so a change to any field fails the tag, and the key id and the plaintext digest in
 * particular cannot be moved to replay a container against a different record.
 *
 * D26: this said the magic and the length could not be authenticated and still be useful, which the AAD has not been
 * true of since it was widened to the whole header. What is true: the magic, the version and the length are also
 * checked structurally before any crypto runs, so a header whose magic or length is wrong is refused with its own
 * sentence instead of arriving as a failed tag. That check is for the sentence a person reads, not for the safety -
 * the tag already covers those bytes.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "hb_types.h"

#define HB_SEAL_MAGIC "HBS1"
#define HB_SEAL_VERSION 1u
#define HB_SEAL_KEY_LEN 32u
#define HB_SEAL_NONCE_LEN 12u
#define HB_SEAL_TAG_LEN 16u
#define HB_SEAL_DIGEST_LEN 32u
/* magic(4) version(1) pad(3) key_id(4) plaintext_len(4) digest(32) */
#define HB_SEAL_HEADER_LEN 48u

typedef enum {
    HB_SEAL_OK = 0,
    HB_SEAL_ERR_MAGIC,    /* not this container, or a version this build does not read */
    HB_SEAL_ERR_LENGTH,   /* the header's length and the bytes present disagree, or the buffer is too small */
    HB_SEAL_ERR_KEY,      /* no key for that id on this device */
    HB_SEAL_ERR_TAG,      /* the tag failed: the payload or an authenticated header field was changed */
    HB_SEAL_ERR_DIGEST,   /* the tag passed and the plaintext does not hash to the header's digest: a writer bug */
} hb_seal_result_t;

const char *hb_seal_result_name(hb_seal_result_t r);

/* Sealed size for a plaintext of `len` bytes, and the plaintext size a container of `sealed_len` bytes holds. */
size_t hb_seal_size(size_t len);
size_t hb_seal_plain_size(size_t sealed_len);

/* Seal `len` bytes into `out` (`out_cap` >= hb_seal_size(len)). key_id names the key; the nonce is random. */
hb_seal_result_t hb_seal(uint32_t key_id, const uint8_t *plain, size_t len, uint8_t *out, size_t out_cap);

/* Whether this build has a key for that id at all. The writer asks before it builds a record, because a record says in
 * its own bytes how it is vouched for and that word has to be decided before the bytes are hashed (Q652 part 3). It
 * answers the same way hb_seal() would: the host build's test key answers for its one id, and on a device with no eFuse
 * HMAC key the answer is false - which is a fact about provisioning, not a failure. */
bool hb_seal_key_present(uint32_t key_id);

/* Open a container. On success `plain` holds the bytes and `*plain_len` the length; the caller's buffer must be
 * hb_seal_plain_size(sealed_len) bytes. A failure leaves no plaintext behind. */
hb_seal_result_t hb_seal_open(const uint8_t *sealed, size_t sealed_len, uint8_t *plain, size_t plain_cap,
                              size_t *plain_len, uint32_t *key_id_out);
