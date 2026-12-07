#pragma once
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
} hb_boot_state_t;

// The decision itself, with no file system and no logging, so it can be tested
// against fixed vectors on the host. manifest may be NULL for "nothing there".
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
