#include "hb_boottrust.h"
#include "hb_hal_image.h"
#include "hb_manifest.h"
#include "hb_hal.h"
#include "hb_log.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

static hb_boot_state_t s_state = HB_BOOT_UNCHECKED;
static char s_why[160] = "the check has not run";

/* Three outcomes, because the caller must not report a read failure as an absent
 * manifest: "there is no manifest" and "there is one I could not read" route to
 * different states, and only the first is a device that never had one (Q92). */
typedef enum { READ_OK = 0, READ_MISSING, READ_UNREADABLE } read_t;

static read_t slurp(const char *path, uint8_t *out, size_t max, size_t *got)
{
    *got = 0;
    FILE *f = fopen(path, "rb");
    if (!f) return errno == ENOENT ? READ_MISSING : READ_UNREADABLE;
    const size_t n = fread(out, 1, max, f);
    const bool over = (fgetc(f) != EOF);   // a file longer than the buffer is truncated
    const bool bad = ferror(f) != 0;
    fclose(f);
    if (bad || over) return READ_UNREADABLE;
    if (n == 0) return READ_UNREADABLE;    // present and empty is not "absent"
    *got = n;
    return READ_OK;
}

hb_boot_state_t hb_boot_trust_check(void)
{
    if (!hb_hal_storage_mounted()) {
        /* Q96, open policy question, not settled here. The manifest lives on
         * /storage, so a missing or unreadable card means the check cannot run, and
         * an UNCHECKED boot is one the gate allows. On a provisioned device that is
         * a way past the manifest check. The threat is not a card - hb_hal_storage_mount
         * mounts a FAT partition named "storage" from the internal SPI flash, and there
         * is no removable medium - it is a mount failure on a damaged volume, which
         * hb_hal_storage.c refuses to format on purpose after Q88. So the attacker
         * model here is "corrupt the volume until the mount fails", not "remove the
         * card". The other side is unchanged: a board flashed from source has no
         * manifest either and must keep working, and from inside the firmware the two
         * are indistinguishable.
         * The owner's leaning, recorded as a leaning and not as a decision: keep it
         * allowed for now, because failing closed would break every development
         * board. That is an argument for the structural fix, not against it - the
         * manifest must not live on a removable partition the firmware will
         * reformat. Three candidates, none shipped without research and a
         * comparison: a dedicated internal partition, NVS, or the manifest region
         * inside the app image. */
        s_state = HB_BOOT_UNCHECKED;
        snprintf(s_why, sizeof s_why, "storage is not mounted, so the manifest was not read");
        HB_LOGW("boot", "manifest unchecked: %s", s_why);
        return s_state;
    }
    const char *root = hb_hal_storage_root();
    const char *profile = hb_hal_board()->profile;
    uint8_t man[HB_MANIFEST_MAX_LEN + 1];
    uint8_t sig[512];
    char p[160];

    snprintf(p, sizeof p, "%s/manifest.bin", root);
    size_t mlen = 0;
    const read_t mr = slurp(p, man, sizeof man, &mlen);
    if (mr == READ_MISSING) {
        s_state = hb_boot_trust_eval(NULL, 0, NULL, 0, profile, NULL, s_why, sizeof s_why);
    } else if (mr == READ_UNREADABLE) {
        /* The check ran and could not finish: that is UNVERIFIABLE, not the
         * not-yet-run state, and the distinction is the point of Q91. */
        s_state = HB_BOOT_UNVERIFIABLE;
        snprintf(s_why, sizeof s_why, "manifest is present but could not be read");
        HB_LOGE("boot", "%s", s_why);
        return s_state;
    } else {
        snprintf(p, sizeof p, "%s/manifest.sig", root);
        size_t siglen = 0;
        const read_t sr = slurp(p, sig, sizeof sig, &siglen);
        if (sr == READ_UNREADABLE) {
            s_state = HB_BOOT_UNVERIFIABLE;
            snprintf(s_why, sizeof s_why, "signature is present but could not be read");
            HB_LOGE("boot", "%s", s_why);
            return s_state;
        }
        /* The length has to be one the named key can produce. Without this a
         * truncated or swapped signature was judged as a wrong signature (Q92). */
        hb_manifest_t m;
        bool have_m = false;
        if (sr == READ_OK) {
            if (hb_manifest_decode(man, mlen, &m) == HB_OK) {
                have_m = true;
                const size_t want = hb_crypto_sig_len_for_key(m.key_id);
                // A range, not a length: see hb_boot_sig_len_ok. This line used to
                // demand exactly the key's maximum, which refused 32 of 40 valid
                // signatures as if they were forgeries (Q97).
                if (!hb_boot_sig_len_ok(siglen, want)) {
                    s_state = HB_BOOT_REFUSED;
                    /* The sentence is built from the guard's own two numbers, not written
                     * beside them: it has been wrong three times that way, most recently
                     * by still claiming a floor of 68 after the floor became the DER
                     * minimum (Q119). */
                    hb_boot_sig_range_str(s_why, sizeof s_why, (unsigned)siglen,
                                          (unsigned)m.key_id, (unsigned)want);
                    HB_LOGE("boot", "manifest REFUSED: %s", s_why);
                    return s_state;
                }
            }
        }
        /* Q416 closed, and Q553/Q732 with it: the running image's digest comes from hb_hal_image_digest(), and a caller
         * that cannot get one passes NULL - which the eval answers as UNVERIFIABLE, never as a pass. "I could not read
         * the image" and "the image matches" stay two different sentences.
         *
         * A3: and the digest covers the window the manifest names, not the partition. A manifest whose image_size is
         * zero or larger than the app partition this device booted from does not describe this device's image at all,
         * so it is REFUSED - a refusal is a verdict about the manifest, while an unreadable partition is only the
         * absence of one, and the two must not trade places. */
        uint8_t running[32];
        bool measured = false;
        if (have_m) {
            const uint32_t cap = hb_hal_image_capacity();
            uint32_t window = 0;
            if (hb_manifest_image_window(&m, cap, &window) != HB_OK) {
                s_state = HB_BOOT_REFUSED;
                snprintf(s_why, sizeof s_why,
                         "manifest names an image of %u byte(s); the app partition holds %u",
                         (unsigned)m.image_size, (unsigned)cap);
                HB_LOGE("boot", "manifest REFUSED: %s", s_why);
                return s_state;
            }
            measured = hb_hal_image_digest(window, running);
        }
        s_state = hb_boot_trust_eval(man, mlen, sr == READ_MISSING ? NULL : sig,
                                     sr == READ_MISSING ? 0 : siglen,
                                     profile, measured ? running : NULL, s_why, sizeof s_why);
        if (getenv("HB_IMAGE_TRACE")) {
            fprintf(stderr, "boot|root=%s|manifest=%zu byte(s)|sig=%zu byte(s)|state=%d|why=%s\n",
                    root, mlen, siglen, (int)s_state, s_why);
        }
    }
    if (s_state == HB_BOOT_VERIFIED) HB_LOGI("boot", "manifest %s", s_why);
    else if (s_state == HB_BOOT_ABSENT) HB_LOGW("boot", "manifest absent: %s", s_why);
    else HB_LOGE("boot", "manifest REFUSED: %s", s_why);
    return s_state;
}

hb_boot_state_t hb_boot_trust_state(char *why, size_t wn)
{
    if (why && wn) snprintf(why, wn, "%s", s_why);
    return s_state;
}
