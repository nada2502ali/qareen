#pragma once
#include "hb_types.h"
#include "hb_crypto.h"   // the error codes the state mapping names
#include <stddef.h>
#include <stdint.h>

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
/* 68 is the smallest a P-256 signature can encode to: SEQUENCE and two INTEGER headers
 * (6 bytes) plus two 32-byte integers with every leading zero trimmed. Anything shorter
 * cannot be a signature for this curve, and the verifier refuses it anyway. */
#define HB_SIG_DER_MIN 68

static inline bool hb_boot_sig_len_ok(size_t siglen, size_t key_max)
{
    if (key_max == 0) return true;              // no known maximum: the verifier decides
    return siglen >= HB_SIG_DER_MIN && siglen <= key_max;
}

hb_boot_state_t hb_boot_trust_eval(const uint8_t *manifest, size_t mlen,
                                   const uint8_t *sig, size_t siglen,
                                   const char *running_profile,
                                   char *why, size_t wn);

const char *hb_boot_state_name(hb_boot_state_t s);

// The device half: read the manifest the board carries, evaluate it once, log
// the result and keep it. Storage that is not up yet is unchecked, not absent,
// because absent means "this device has no manifest" and a board flashed from
// source is entitled to say exactly that.
hb_boot_state_t hb_boot_trust_check(void);
hb_boot_state_t hb_boot_trust_state(char *why, size_t wn);
