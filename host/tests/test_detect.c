// Vectors for the defensive rule engine. These are the contract: a rule that
// does not pass every line here is not built, and a rule that fires on a
// negative control is worse than no rule (file 19, 19.5).

#include "hb_detect.h"
#include <stdio.h>
#include <string.h>

static int s_fail, s_pass;
#define CHECK(cond, name) do { \
    if (cond) { s_pass++; } \
    else { s_fail++; printf("FAIL %s (line %d)\n", name, __LINE__); } \
} while (0)

static void frame(hb_frame_t *f, uint8_t type, const char *ssid, uint8_t sec, uint8_t akm,
                  uint8_t transition, uint8_t pmf, uint8_t bssid_last, uint16_t chan, uint32_t ts)
{
    memset(f, 0, sizeof(*f));
    f->type = type;
    size_t l = ssid ? strlen(ssid) : 0;
    if (l > 32) l = 32;
    memcpy(f->ssid, ssid ? ssid : "", l);
    f->ssid_len = (uint8_t)l;
    f->sec = sec; f->akm = akm; f->transition = transition; f->pmf = pmf;
    memset(f->bssid, 0x10, 6); f->bssid[5] = bssid_last;
    memset(f->src, 0x10, 6);   f->src[5] = bssid_last;
    f->chan = chan;
    f->ts_ms = ts;
    f->rssi = -50;
}

static void beacon_at(const char *ssid, uint8_t sec, uint8_t akm, uint8_t transition,
                      uint8_t bssid_last, uint16_t chan, uint32_t ts, hb_finding_t *out, size_t *n)
{
    hb_frame_t f;
    frame(&f, HB_FR_BEACON, ssid, sec, akm, transition, HB_PMF_NONE, bssid_last, chan, ts);
    *n = hb_detect_feed(&f, out, 8);
}

int main(void)
{
    hb_finding_t out[8];
    size_t n;
    hb_frame_t f;

    // --- R1 deauth flood ----------------------------------------------------
    hb_detect_reset();
    for (int i = 0; i < 4; i++) {
        frame(&f, HB_FR_DEAUTH, "", HB_SEC_WPA2, 0, 0, HB_PMF_NONE, 1, 6, 1000u + (uint32_t)i * 100u);
        f.reason = 7;
        n = hb_detect_feed(&f, out, 8);
        CHECK(n == 0, "R1: 4 deauth in 10s must not fire");
    }
    hb_detect_reset();          // the burst below is measured on its own
    size_t alerts = 0;
    for (int i = 0; i < 20; i++) {
        frame(&f, HB_FR_DEAUTH, "", HB_SEC_WPA2, 0, 0, HB_PMF_NONE, 1, 6, 2000u + (uint32_t)i * 100u);
        f.reason = (i < 15) ? 7 : 1;
        n = hb_detect_feed(&f, out, 8);
        for (size_t k = 0; k < n; k++) {
            if (out[k].rule == HB_RULE_DEAUTH && out[k].sev == HB_SEV_ALERT) {
                alerts++;
                CHECK(out[k].reason_top[0] == 7, "R1: most frequent reason code first");
                CHECK(out[k].reason_n[0] == 15, "R1: reason code count");
                CHECK(out[k].radio == 0, "R1: finding says which radio");
                CHECK(out[k].chan == 6, "R1: finding says which channel");
            }
        }
    }
    CHECK(alerts == 1, "R1: fires once, not on every frame past the threshold");

    // Window expiry: the burst ages out, a single frame later must not fire.
    frame(&f, HB_FR_DEAUTH, "", HB_SEC_WPA2, 0, 0, HB_PMF_NONE, 1, 6, 30000u);
    n = hb_detect_feed(&f, out, 8);
    CHECK(n == 0, "R1: expired window does not fire");

    // PMF: the detector cannot see the frames and must say so.
    hb_detect_reset();
    for (int i = 0; i < 25; i++) {
        frame(&f, HB_FR_DEAUTH, "", HB_SEC_WPA3, 0, 0, HB_PMF_REQUIRED, 2, 11, 1000u + (uint32_t)i * 50u);
        f.reason = 3;
        n = hb_detect_feed(&f, out, 8);
        if (n) {
            CHECK(out[0].blind, "R1: PMF-required network marks the finding blind");
            CHECK(out[0].conf == HB_CONF_NONE, "R1: blind finding carries no confidence");
        }
    }

    // --- R2 beacon flood ----------------------------------------------------
    hb_detect_reset();
    char name[33];
    size_t fired = 0;
    for (int i = 0; i < 10; i++) {
        snprintf(name, sizeof(name), "net-%02d", i);
        beacon_at(name, HB_SEC_WPA2, 0, 0, (uint8_t)i, 6, 1000u, out, &n);
        fired += n;
    }
    CHECK(fired == 0, "R2: 10 SSIDs in a minute is not a flood");
    for (int i = 10; i < 45; i++) {
        snprintf(name, sizeof(name), "net-%02d", i);
        beacon_at(name, HB_SEC_WPA2, 0, 0, (uint8_t)i, 6, 2000u, out, &n);
        fired += n;
    }
    CHECK(fired >= 1, "R2: 45 distinct SSIDs fires");

    // --- R3 probe flood -----------------------------------------------------
    hb_detect_reset();
    size_t probes = 0;
    for (int i = 0; i < 150; i++) {
        frame(&f, HB_FR_PROBE_REQ, "", HB_SEC_OPEN, 0, 0, HB_PMF_NONE, (uint8_t)(i & 0xff), 1, 1000u + (uint32_t)i * 10u);
        n = hb_detect_feed(&f, out, 8);
        probes += n;
    }
    CHECK(probes == 1, "R3: one burst is one finding");
    hb_detect_reset();
    size_t probes2 = 0;
    for (int i = 0; i < 150; i++) {
        frame(&f, HB_FR_PROBE_REQ, "", HB_SEC_OPEN, 0, 0, HB_PMF_NONE, (uint8_t)(i & 0xff), 1, 1000u + (uint32_t)i * 10u);
        n = hb_detect_feed(&f, out, 8);
        probes2 += n;
    }
    CHECK(probes2 == 1, "R3: reset clears the fired timestamp, so the next burst fires again");

    // --- R4a same SSID, second BSSID ---------------------------------------
    hb_detect_reset();
    beacon_at("cafe", HB_SEC_WPA2, 0, 0, 1, 6, 1000u, out, &n);
    CHECK(n == 0, "R4a: one BSSID is nothing");
    beacon_at("cafe", HB_SEC_WPA2, 0, 0, 2, 11, 2000u, out, &n);
    CHECK(n == 1 && out[0].rule == HB_RULE_TWIN_BSSID && out[0].conf == HB_CONF_LOW,
          "R4a: same SSID on a second BSSID, low confidence");
    CHECK(n == 1 && out[0].chan == 11 && out[0].other_chan == 6 && out[0].gap_ms == 1000u,
          "R4a: finding carries both channels and the gap between sightings");

    // --- R4b mismatches ----------------------------------------------------
    hb_detect_reset();
    beacon_at("hotel", HB_SEC_WPA2, 0, 0, 1, 6, 1000u, out, &n);
    beacon_at("hotel", HB_SEC_OPEN, 0, 0, 2, 6, 2000u, out, &n);
    CHECK(n == 2, "R4b: open next to WPA2 fires the bssid and the security finding");
    int sec_found = 0;
    for (size_t k = 0; k < n; k++)
        if (out[k].rule == HB_RULE_TWIN_SEC && out[k].conf == HB_CONF_HIGH) sec_found = 1;
    CHECK(sec_found, "R4b: open versus WPA2-PSK is high confidence");

    hb_detect_reset();
    beacon_at("corp", HB_SEC_WPA2, 0, 0, 1, 6, 1000u, out, &n);
    beacon_at("corp", HB_SEC_WPA2, 1, 0, 2, 6, 2000u, out, &n);
    sec_found = 0;
    for (size_t k = 0; k < n; k++) if (out[k].rule == HB_RULE_TWIN_SEC) sec_found = 1;
    CHECK(sec_found, "R4b: PSK versus enterprise fires");

    // Negative controls: the four exclusions.
    hb_detect_reset();
    beacon_at("home", HB_SEC_WPA2, 0, 0, 1, 6, 1000u, out, &n);
    beacon_at("home", HB_SEC_WPA3, 0, 0, 2, 6, 2000u, out, &n);
    sec_found = 0;
    for (size_t k = 0; k < n; k++) if (out[k].rule == HB_RULE_TWIN_SEC) sec_found = 1;
    CHECK(!sec_found, "R4b negative: WPA2-PSK versus WPA3-PSK is a network mid-upgrade");

    hb_detect_reset();
    beacon_at("home", HB_SEC_WPA2, 0, 0, 1, 6, 1000u, out, &n);
    beacon_at("home", HB_SEC_WPA3, 0, 1, 2, 6, 2000u, out, &n);
    sec_found = 0;
    for (size_t k = 0; k < n; k++) if (out[k].rule == HB_RULE_TWIN_SEC) sec_found = 1;
    CHECK(!sec_found, "R4b negative: WPA3 transition mode versus WPA2-PSK");

    hb_detect_reset();
    beacon_at("home", HB_SEC_WPA2, 0, 0, 1, 36, 1000u, out, &n);
    beacon_at("home", HB_SEC_WPA3, 0, 0, 2, 37, 2000u, out, &n);   // 6 GHz
    sec_found = 0;
    for (size_t k = 0; k < n; k++) if (out[k].rule == HB_RULE_TWIN_SEC) sec_found = 1;
    CHECK(!sec_found, "R4b negative: 6 GHz WPA3 next to 5 GHz WPA2");

    hb_detect_reset();
    beacon_at("", HB_SEC_OPEN, 0, 0, 1, 6, 1000u, out, &n);
    beacon_at("", HB_SEC_WPA2, 0, 0, 2, 6, 2000u, out, &n);
    sec_found = 0;
    for (size_t k = 0; k < n; k++) if (out[k].rule == HB_RULE_TWIN_SEC) sec_found = 1;
    CHECK(!sec_found, "R4b negative: two unnamed networks are not twins");

    // --- ageing -------------------------------------------------------------
    hb_detect_reset();
    beacon_at("office", HB_SEC_WPA2, 0, 0, 1, 6, 1000u, out, &n);
    beacon_at("office", HB_SEC_WPA2, 0, 0, 2, 6, 1000u + 61000u, out, &n);
    CHECK(n == 0, "R4a: an entry older than the beacon window is aged out");

    // --- R4c baseline ------------------------------------------------------
    hb_detect_reset();
    uint8_t home[6] = { 0x10, 0x10, 0x10, 0x10, 0x10, 0x01 };
    CHECK(hb_detect_baseline_add("myhome", HB_CLASS_WPA2_PSK, home), "R4c: baseline entry accepted");
    beacon_at("myhome", HB_SEC_WPA2, 0, 0, 1, 6, 1000u, out, &n);
    CHECK(n == 0, "R4c: the baseline BSSID is not a deviation");
    beacon_at("myhome", HB_SEC_WPA2, 0, 0, 9, 6, 2000u, out, &n);
    int base_found = 0;
    for (size_t k = 0; k < n; k++)
        if (out[k].rule == HB_RULE_TWIN_BASELINE && out[k].conf == HB_CONF_MEDIUM) base_found = 1;
    CHECK(base_found, "R4c: a BSSID outside the baseline fires at medium confidence");

    beacon_at("stranger", HB_SEC_WPA2, 0, 0, 7, 6, 3000u, out, &n);
    base_found = 0;
    for (size_t k = 0; k < n; k++) if (out[k].rule == HB_RULE_TWIN_BASELINE) base_found = 1;
    CHECK(!base_found, "R4c: an SSID that is not in the baseline says nothing");

    // --- R5 known network now open -----------------------------------------
    hb_detect_reset();
    hb_detect_baseline_add("myhome2", HB_CLASS_WPA2_PSK, home);
    beacon_at("myhome2", HB_SEC_OPEN, 0, 0, 1, 6, 1000u, out, &n);
    int down_found = 0;
    for (size_t k = 0; k < n; k++)
        if (out[k].rule == HB_RULE_OPEN_DOWNGRADE && out[k].sev == HB_SEV_ALERT) down_found = 1;
    CHECK(down_found, "R5: a known network now open is an alert");

    printf("%d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
