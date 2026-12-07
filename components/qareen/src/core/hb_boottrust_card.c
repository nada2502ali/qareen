#include "hb_boottrust.h"
#include "hb_manifest.h"
#include "hb_hal.h"
#include "hb_log.h"
#include <stdio.h>
#include <string.h>

static hb_boot_state_t s_state = HB_BOOT_UNCHECKED;
static char s_why[160] = "the check has not run";

static size_t slurp(const char *path, uint8_t *out, size_t max)
{
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    size_t n = fread(out, 1, max, f);
    fclose(f);
    return n;
}

hb_boot_state_t hb_boot_trust_check(void)
{
    if (!hb_hal_storage_mounted()) {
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
    size_t mlen = slurp(p, man, sizeof man);
    if (mlen == 0) {
        s_state = hb_boot_trust_eval(NULL, 0, NULL, 0, profile, s_why, sizeof s_why);
    } else {
        snprintf(p, sizeof p, "%s/manifest.sig", root);
        size_t siglen = slurp(p, sig, sizeof sig);
        s_state = hb_boot_trust_eval(man, mlen, sig, siglen, profile, s_why, sizeof s_why);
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
