// Q357: the gated writer for HB_EFFECT_BASELINE_SET. See hb_baseline.h for why it is not in hb_detect.c.
#include "hb_baseline.h"
#include "hb_detect.h"
#include <stdio.h>
#include <string.h>

hb_result_t hb_baseline_body(void *ctx, hb_effect_proof_t *proof)
{
    const hb_baseline_change_t *c = (const hb_baseline_change_t *)ctx;
    if (!c || !c->ssid || !c->ssid[0]) return HB_ERR_ARG;

    char bssid[18] = "none";
    if (c->bssid) {
        snprintf(bssid, sizeof bssid, "%02x:%02x:%02x:%02x:%02x:%02x",
                 c->bssid[0], c->bssid[1], c->bssid[2], c->bssid[3], c->bssid[4], c->bssid[5]);
    }
    /* The value a verifier filters on: which network, which security class, which BSSID, and whether this was a
     * mark or a forget. The boot is not repeated here - the authorisation record carries boot_id already. */
    char value[80];
    snprintf(value, sizeof value, "%.32s/%s/%s", c->ssid, hb_class_name((hb_sec_class_t)c->sec), bssid);

    if (c->forget) {
        if (!hb_detect_baseline_forget(c->ssid)) {
            /* Nothing was there. The record says so rather than claiming a removal: a forget that found nothing
             * is still a decision the operator made, and the two must not read the same. */
            if (proof) hb_effect_proof_set(proof, false, "baseline_forget", "no such entry");
            return HB_ERR_ARG;
        }
        if (proof) hb_effect_proof_set(proof, true, "baseline_forget", value);
        return HB_OK;
    }
    if (!hb_detect_baseline_add(c->ssid, c->sec, c->bssid)) {
        if (proof) hb_effect_proof_set(proof, false, "baseline_add", "baseline full");
        return HB_ERR_NOMEM;
    }
    if (proof) hb_effect_proof_set(proof, true, "baseline_add", value);
    return HB_OK;
}

hb_result_t hb_baseline_set(const char *ssid, uint8_t sec, const uint8_t bssid[6], bool forget,
                            const char *source)
{
    if (!ssid || !ssid[0]) return HB_ERR_ARG;
    hb_baseline_change_t c = { .ssid = ssid, .sec = sec, .bssid = bssid, .forget = forget };
    hb_gate_decision_t d = HB_GATE_ALLOW;
    const hb_result_t r = hb_effect_run_gated(HB_EFFECT_BASELINE_SET, 0, HB_AUTH_SCOPE_TOKEN,
                                              source ? source : "detect:baseline", hb_baseline_body, &c, &d);
    if (d != HB_GATE_ALLOW) return HB_ERR_PERM;
    return r;
}
