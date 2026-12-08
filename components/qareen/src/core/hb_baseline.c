// Q357: the gated writer for HB_EFFECT_BASELINE_SET. See hb_baseline.h for why it is not in hb_detect.c.
#include "hb_baseline.h"
#include "hb_detect.h"
#include <stdio.h>
#include <string.h>

static void proof_value(char *value, size_t cap, const char *ssid, uint8_t sec,
                        const uint8_t *bssid)
{
    /* BSSID and class first, SSID last and escaped: the proof value is cut
     * at 63 chars by hb_effect_proof_set and interpolated into a JSON
     * record, so a long or quote-bearing SSID must neither push the BSSID
     * out of the record nor break out of the string. */
    char esc[48];
    size_t w = 0;
    for (size_t i = 0; ssid[i] && w + 7 < sizeof esc; i++) {
        const unsigned char ch = (unsigned char)ssid[i];
        if (ch == '"' || ch == '\\' || ch == '/') { esc[w++] = '\\'; esc[w++] = (char)ch; }
        else if (ch >= 0x20 && ch < 0x7f) esc[w++] = (char)ch;
        /* Valid JSON escape: \xNN is not JSON and broke the record. */
        else w += (size_t)snprintf(esc + w, sizeof esc - w, "\\u%04x", ch);
    }
    esc[w] = 0;
    if (bssid)
        snprintf(value, cap, "%02x:%02x:%02x:%02x:%02x:%02x/%s/%s",
                 bssid[0], bssid[1], bssid[2], bssid[3], bssid[4], bssid[5],
                 hb_class_name((hb_sec_class_t)sec), esc);
    else
        snprintf(value, cap, "none/%s/%s", hb_class_name((hb_sec_class_t)sec), esc);
}

hb_result_t hb_baseline_body(void *ctx, hb_effect_proof_t *proof)
{
    const hb_baseline_change_t *c = (const hb_baseline_change_t *)ctx;
    if (!c || !c->ssid || !c->ssid[0]) return HB_ERR_ARG;

    char value[80];
    proof_value(value, sizeof value, c->ssid, c->sec, c->bssid);

    if (c->forget) {
        /* Record the entry actually removed, not the caller's placeholders. */
        hb_baseline_entry_t entries[16];
        const size_t n = hb_detect_baseline_list(entries, 16);
        for (size_t i = 0; i < n; i++)
            if (strncmp(entries[i].ssid, c->ssid, 32) == 0)
                proof_value(value, sizeof value, entries[i].ssid,
                            entries[i].sec, entries[i].bssid);
        if (!hb_detect_baseline_forget(c->ssid)) {
            if (proof) hb_effect_proof_set(proof, false, "baseline_forget", "no such entry");
            return HB_ERR_ARG;
        }
        if (proof) hb_effect_proof_set(proof, true, "baseline_forget", value);
        return HB_OK;
    }
    if (!c->bssid || strlen(c->ssid) > 32 || c->sec > HB_CLASS_UNKNOWN) {
        if (proof) hb_effect_proof_set(proof, false, "baseline_add", "invalid entry");
        return HB_ERR_ARG;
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
    const hb_result_t r = hb_effect_run_gated(HB_EFFECT_BASELINE_SET, 0,
                                              source ? source : "detect:baseline", hb_baseline_body, &c, &d);
    if (d != HB_GATE_ALLOW) return HB_ERR_PERM;
    return r;
}
