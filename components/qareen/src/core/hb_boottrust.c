#include "hb_boottrust.h"
#include "hb_manifest.h"
#include "hb_crypto.h"
#include <stdio.h>
#include <string.h>

const char *hb_boot_state_name(hb_boot_state_t s)
{
    switch (s) {
    case HB_BOOT_VERIFIED: return "verified";
    case HB_BOOT_ABSENT:   return "absent";
    case HB_BOOT_REFUSED:  return "refused";
    case HB_BOOT_UNVERIFIABLE: return "unverifiable";
    default:               return "unchecked";
    }
}

hb_boot_state_t hb_boot_trust_eval(const uint8_t *manifest, size_t mlen,
                                   const uint8_t *sig, size_t siglen,
                                   const char *running_profile,
                                   char *why, size_t wn)
{
    if (why && wn) why[0] = 0;
    if (!manifest || mlen == 0) {
        if (why && wn) snprintf(why, wn, "no manifest on this device");
        return HB_BOOT_ABSENT;
    }
    // A manifest with no signature is not a weaker check, it is none: refuse it
    // rather than fall through to the signature test and call the failure a bad
    // signature.
    if (!sig || siglen == 0) {
        if (why && wn) snprintf(why, wn, "manifest present with no signature");
        return HB_BOOT_REFUSED;
    }
    if (mlen > HB_MANIFEST_MAX_LEN) {
        if (why && wn) snprintf(why, wn, "manifest is %u bytes, longer than any valid one",
                                (unsigned)mlen);
        return HB_BOOT_REFUSED;
    }

    hb_manifest_t m;
    hb_result_t r = hb_manifest_decode(manifest, mlen, &m);
    if (r != HB_OK) {
        if (why && wn) snprintf(why, wn, "manifest does not decode (%s)",
                                hb_crypto_strerror(r));
        return HB_BOOT_REFUSED;
    }
    r = hb_manifest_verify(manifest, mlen, sig, siglen, m.key_id);
    if (r != HB_OK) {
        /* A missing key is not a bad signature. Saying "signature does not verify"
         * for a device that holds no key sends the operator to look for tampering
         * that did not happen (Q91). */
        if (r == HB_ERR_MANIFEST_KEY) {
            if (why && wn) snprintf(why, wn,
                                    "manifest names key %u; this device holds no key to check it",
                                    (unsigned)m.key_id);
        } else if (why && wn) {
            snprintf(why, wn, "signature does not verify (%s)", hb_crypto_strerror(r));
        }
        return hb_boot_state_for_verify(r);
    }
    r = hb_manifest_check_target(&m, running_profile);
    if (r != HB_OK) {
        if (why && wn) snprintf(why, wn, "manifest names %s, this board is %s",
                                m.hw_target, running_profile ? running_profile : "unknown");
        return HB_BOOT_REFUSED;
    }
    if (why && wn) snprintf(why, wn, "manifest v%u for %s, signature verified",
                            (unsigned)m.version, m.hw_target);
    return HB_BOOT_VERIFIED;
}
