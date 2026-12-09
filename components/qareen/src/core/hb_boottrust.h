#pragma once
#include "hb_types.h"
#include "hb_crypto.h"   // the error codes the state mapping names
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

// What the device knows about the manifest it booted under.
//
// Three answers, and they are different on purpose. A board flashed from source
// has no manifest, which is not a failure and must not look like a pass; a
// manifest that is present and wrong is a refusal with a reason; and only a
// manifest that names this board and verifies is verified. There is no fourth
// state that means "probably fine".

typedef enum {
    HB_BOOT_UNCHECKED = 0,   // the check has not run yet
    HB_BOOT_VERIFIED,        // present, signature good, names this board
    HB_BOOT_ABSENT,          // no manifest on the device
    HB_BOOT_REFUSED,         // present and wrong, and the reason is known
    HB_BOOT_UNVERIFIABLE,    // present, but this device holds no key to check it
} hb_boot_state_t;

/* "I cannot check this" and "I checked and it is wrong" are different states and
 * must not read the same. The return code already tells them apart; mapping both to
 * REFUSED one line later threw that away, so a device with no key looked like a
 * device with a bad image. Named UNVERIFIABLE rather than UNCHECKED because
 * HB_BOOT_UNCHECKED already means "the check has not run yet" - folding the two
 * would hide the distinction this exists to make. */
static inline hb_boot_state_t hb_boot_state_for_verify(hb_result_t r)
{
    if (r == HB_OK) return HB_BOOT_VERIFIED;
    if (r == HB_ERR_MANIFEST_KEY) return HB_BOOT_UNVERIFIABLE;
    return HB_BOOT_REFUSED;
}

// The decision itself, with no file system and no logging, so it can be tested
// against fixed vectors on the host. manifest may be NULL for "nothing there".
// Is this signature length one the named key could have produced?
//
// DER is a range, not a length. An ECDSA P-256 signature is a SEQUENCE of two
// INTEGERs, and each INTEGER drops its leading zero bytes, so the same key signs to
// 68, 70, 71 or 72 bytes depending on the nonce it drew that run. Demanding exactly
// the key's maximum refused 32 of 40 valid signatures produced with the repo's own
// fixture key - 12 came out at 70, 20 at 71 and 8 at 72 - which is Q97: a device that
// cannot verify a manifest it should trust, at random. The floor here only rejects a
// length no signature for this key can have; whether the bytes are a valid signature is
// the crypto verifier's decision, not this one's.
/* The structural minimum of a DER SEQUENCE of two INTEGERs: 2 header bytes plus 3 for
 * each INTEGER at its shortest (tag, length, one byte). 8, not 68. The 68 this constant
 * used to hold assumed both integers fill 32 bytes, but DER trims every leading zero, so
 * a 67-byte signature occurs about once in a few hundred signings and the floor refused
 * it - Q97's class at low probability, and arithmetic rather than measurement: the
 * 40-signature run says nothing about a window that opens once in 65,536. The verifier
 * decides whether the bytes are a signature; this only rejects a length no DER sequence
 * can have. */
#define HB_SIG_DER_MIN 8

// The refusal sentence for a signature length outside the range, built from the same two
// numbers the guard uses - the floor macro and the key's maximum. It has been wrong in the
// same direction three times while it was written by hand beside a guard that had a
// constant: Q97's guard claimed an exact length, its fix made the sentence claim 68, and
// lowering the floor left the sentence at 68 (Q119). A value that can be derived is.
static inline void hb_boot_sig_range_str(char *out, size_t n, unsigned siglen,
                                         unsigned key_id, unsigned key_max)
{
    snprintf(out, n, "signature is %u bytes; key %u produces %u to %u",
             siglen, key_id, (unsigned)HB_SIG_DER_MIN, key_max);
}

static inline bool hb_boot_sig_len_ok(size_t siglen, size_t key_max)
{
    if (key_max == 0) return true;              // no known maximum: the verifier decides
    return siglen >= HB_SIG_DER_MIN && siglen <= key_max;
}

// Does this state mean the device should stop at the recovery surface? One predicate,
// because two places asked the question separately and answered differently: the UI sent
// every state but VERIFIED to recovery, and the console treated ABSENT as normal - so a
// board built from source, which has no manifest, booted into a full-screen stop that the
// console called normal, and nobody had seen the launcher on a real board without first
// passing a stop screen (Q13). ABSENT is a development board, not a device in trouble:
// there is nothing present to be wrong.
static inline bool hb_boot_requires_recovery(hb_boot_state_t st)
{
    return st != HB_BOOT_VERIFIED && st != HB_BOOT_ABSENT;
}

/* Q416 closed: the manifest carries the digest and the size of the image it authorises, and nothing compared them
 * with the image the device is running - so a manifest for one image authorised any image, and every other
 * check in this file was a check on the paper rather than on the thing the paper is about.
 *
 * `running_image_sha` is the digest of the image this device booted, or NULL when the caller has not
 * measured one. A NULL is not a pass: the state is UNVERIFIABLE and the reason says the image was not
 * measured, because "I did not look" and "it matches" must not read the same. The device half that would
 * measure it - reading the app partition at boot and hashing it - is not in this build; see hb_boot_trust_check. */
hb_boot_state_t hb_boot_trust_eval(const uint8_t *manifest, size_t mlen,
                                   const uint8_t *sig, size_t siglen,
                                   const char *running_profile,
                                   const uint8_t *running_image_sha,
                                   char *why, size_t wn);

const char *hb_boot_state_name(hb_boot_state_t s);

// The device half: read the manifest the board carries, evaluate it once, log
// the result and keep it. Storage that is not up yet is unchecked, not absent,
// because absent means "this device has no manifest" and a board flashed from
// source is entitled to say exactly that.
hb_boot_state_t hb_boot_trust_check(void);
hb_boot_state_t hb_boot_trust_state(char *why, size_t wn);
