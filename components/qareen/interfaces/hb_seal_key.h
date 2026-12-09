#pragma once
/* Where the sealing key comes from. The container never holds a key: it asks this for one, uses it for the length of
 * one seal, and zeroes it. The device answer is the eFuse HMAC key (purpose 8); the host answer is a test key, and
 * check_seal_key.py refuses a device build that can reach it.
 *
 * Every refusal has a name because the failure that matters here is the one that looks like success: a key of zeros
 * that seals happily. That case is UNPROVISIONED, not OK.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define HB_SEAL_KEY_ID 1u
#define HB_SEAL_KEY_BYTES 32u

typedef enum {
    HB_SEAL_KEY_OK = 0,
    HB_SEAL_KEY_UNPROVISIONED,  /* no block carries the HMAC purpose, the block is empty, or it reads back as zeros */
    HB_SEAL_KEY_READ_PROTECTED, /* there is a key and this build cannot read it */
    HB_SEAL_KEY_READ_FAILED,    /* the read failed for another reason */
} hb_seal_key_result_t;

/* The sentence for a refusal. In a file with no ESP-IDF dependency, so the host suites assert the same words the
 * device reports rather than their own copy of them. */
const char *hb_seal_key_result_name(hb_seal_key_result_t r);

/* True when every byte is zero. An all-zero block is not a key: it is an unprovisioned one, and the caller refuses
 * it by name. Here rather than in the device file so a host suite can assert the predicate. */
bool hb_seal_key_all_zero(const uint8_t *key, size_t len);

/* Read the key for `key_id` into `out`. The caller owns `out` and zeroes it; this never logs it, returns it or
 * stores it. The device definition is hb_efuse_key.c; the host suites define it themselves. */
hb_seal_key_result_t hb_seal_key_read(uint32_t key_id, uint8_t out[HB_SEAL_KEY_BYTES]);
