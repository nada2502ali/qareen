// deps: ../../components/qareen/src/core/hb_detect.c ../../components/qareen/src/core/hb_rsn.c ../../components/qareen/src/core/hb_log.c ../tests/stub_hal.c
// caps: C29 — this suite names the claim it proves the logic of.
// Vectors for the defensive rule engine. These are the contract: a rule that
// does not pass every line here is not built, and a rule that fires on a
// negative control is worse than no rule (file 19, 19.5).

#include "hb_detect.h"
#include <stdio.h>
#include <string.h>
#include <stdint.h>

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

static size_t raw_beacon(uint8_t *fr, const char *ssid, const uint8_t bssid[6],
                         int akm_type, bool privacy, bool pmf_required)
{
    memset(fr, 0, 96);
    fr[0] = 0x80;
    memset(&fr[4], 0xFF, 6);
    memcpy(&fr[10], bssid, 6);
    memcpy(&fr[16], bssid, 6);
    if (privacy) fr[34] = 0x10;
    size_t at = 36;
    const size_t sl = strlen(ssid);
    fr[at++] = 0;
    fr[at++] = (uint8_t)sl;
    memcpy(&fr[at], ssid, sl);
    at += sl;
    if (akm_type >= 0) {
        static const uint8_t rsn[] = {
            48, 20, 0x01, 0x00, 0x00, 0x0f, 0xac, 0x04,
            0x01, 0x00, 0x00, 0x0f, 0xac, 0x04,
            0x01, 0x00, 0x00, 0x0f, 0xac, 0x02, 0x00, 0x00
        };
        memcpy(&fr[at], rsn, sizeof rsn);
        fr[at + 19] = (uint8_t)akm_type;
        if (pmf_required) fr[at + 20] = 0xc0;
        at += sizeof rsn;
    }
    return at;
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

    // --- R1 decay: a quiet BSSID can report a second attack ------------------
    /* The ladder used to be a ratchet: once a BSSID reached ALERT, nothing brought it down, so a second attack on
     * the same network was counted and reported nowhere. The severity now loses a step per quiet 10 s window, and
     * the rule compares the decayed value - which is also what hb_detect_deauth_sev() answers, so a page drawing
     * it cannot disagree with the rule that fired. */
    {
        const uint8_t x[6] = { 0x10, 0x10, 0x10, 0x10, 0x10, 1 };   /* the BSSID frame() builds */
        hb_detect_reset();
        for (int i = 0; i < 20; i++) {
            frame(&f, HB_FR_DEAUTH, "", HB_SEC_WPA2, 0, 0, HB_PMF_NONE, 1, 6, 100000u + (uint32_t)i * 100u);
            f.reason = 7;
            n = hb_detect_feed(&f, out, 8);
        }
        CHECK(hb_detect_deauth_sev(x, 102000u) == HB_SEV_ALERT, "R1 decay: a fresh burst leaves X at ALERT");
        CHECK(hb_detect_deauth_sev(x, 102000u + 10000u) == HB_SEV_WATCH,
              "R1 decay: one quiet window drops ALERT to WATCH");
        CHECK(hb_detect_deauth_sev(x, 102000u + 20000u) == HB_SEV_NONE,
              "R1 decay: two quiet windows return X to baseline");
        CHECK(hb_detect_deauth_sev(x, 102000u + 20000u + 3600000u) == HB_SEV_NONE,
              "R1 decay: a long quiet stays at baseline rather than wrapping back up");
        /* The other direction, which is the one a merge gets wrong: frames keep arriving, so the quiet never happens
         * and the severity must NOT fall. This pins the meaning of the timestamp the decay measures from - it is when
         * the counter was last set, refreshed on every frame that counts, not the moment of the last finding. A
         * resolution that refreshed it only when the severity rose would let 25 s of ordinary frames decay a live
         * ALERT to nothing, and the network would go quiet on the page while the attack continued. */
        {
            const uint8_t y[6] = { 0x10, 0x10, 0x10, 0x10, 0x10, 1 };
            hb_detect_reset();
            for (int i = 0; i < 20; i++) {
                frame(&f, HB_FR_DEAUTH, "", HB_SEC_WPA2, 0, 0, HB_PMF_NONE, 1, 6, 300000u + (uint32_t)i * 100u);
                f.reason = 7;
                n = hb_detect_feed(&f, out, 8);
            }
            CHECK(hb_detect_deauth_sev(y, 302000u) == HB_SEV_ALERT, "R1 decay: a burst at 300 s leaves X at ALERT");
            /* One deauth every second for 25 s: never enough in one window to raise the severity, always enough to
             * say the network is still being attacked. */
            for (int i = 0; i < 25; i++) {
                frame(&f, HB_FR_DEAUTH, "", HB_SEC_WPA2, 0, 0, HB_PMF_NONE, 1, 6,
                      302000u + 1000u + (uint32_t)i * 1000u);
                f.reason = 7;
                n = hb_detect_feed(&f, out, 8);
            }
            CHECK(hb_detect_deauth_sev(y, 302000u + 1000u + 24u * 1000u) == HB_SEV_ALERT,
                  "R1 decay: 25 s of ordinary frames does not decay a live ALERT");
        }

        /* The twenty-minute case: a larger burst after the quiet is a second finding, not a silent count. */
        const uint32_t t0 = 102000u + 20u * 60u * 1000u;
        size_t second = 0;
        for (int i = 0; i < 25; i++) {
            frame(&f, HB_FR_DEAUTH, "", HB_SEC_WPA2, 0, 0, HB_PMF_NONE, 1, 6, t0 + (uint32_t)i * 100u);
            f.reason = 7;
            n = hb_detect_feed(&f, out, 8);
            for (size_t k = 0; k < n; k++)
                if (out[k].rule == HB_RULE_DEAUTH && out[k].sev == HB_SEV_ALERT) second++;
        }
        CHECK(second == 1, "R1 decay: a second burst twenty minutes later is a second finding");
        /* And a small burst after the quiet is a fresh WATCH rather than a suppressed one. */
        hb_detect_reset();
        for (int i = 0; i < 20; i++) {
            frame(&f, HB_FR_DEAUTH, "", HB_SEC_WPA2, 0, 0, HB_PMF_NONE, 1, 6, 200000u + (uint32_t)i * 100u);
            f.reason = 7;
            n = hb_detect_feed(&f, out, 8);
        }
        const uint32_t t1 = 202000u + 20000u;
        size_t watches = 0;
        for (int i = 0; i < 6; i++) {
            frame(&f, HB_FR_DEAUTH, "", HB_SEC_WPA2, 0, 0, HB_PMF_NONE, 1, 6, t1 + (uint32_t)i * 100u);
            f.reason = 7;
            n = hb_detect_feed(&f, out, 8);
            for (size_t k = 0; k < n; k++)
                if (out[k].rule == HB_RULE_DEAUTH && out[k].sev == HB_SEV_WATCH) watches++;
        }
        CHECK(watches == 1, "R1 decay: a small burst after the quiet is a fresh WATCH, not a suppressed one");

        /* A6: the second flood after a trickle, which is the case the level alone cannot answer. The held severity is
         * what keeps the page from going quiet during an attack - it is refreshed by every frame that counts, and R1's
         * case above holds that - but a level has no edge, so the old rule saw sev <= b->sev on a second flood and
         * produced nothing at all. This is the edge's case: a flood, then one deauth every 9 s for a minute (two
         * frames in any window, under WATCH, so the severity holds and nothing fires), then a second flood.
         *
         * What this gives up, said here so the next reader does not read the fix as more than it is: a second slow
         * trickle on a BSSID whose severity never fell produces no new finding, only the held severity. A level that
         * never fell has no edge, and inventing one would mean a finding per window for a sustained attack. */
        {
            const uint8_t z[6] = { 0x10, 0x10, 0x10, 0x10, 0x10, 1 };   /* the BSSID frame() builds */
            hb_detect_reset();
            int fired_first = 0;
            uint32_t t = 500000u;
            for (int i = 0; i < 20; i++) {
                frame(&f, HB_FR_DEAUTH, "", HB_SEC_WPA2, 0, 0, HB_PMF_NONE, 1, 6, t + (uint32_t)i * 100u);
                f.reason = 7;
                n = hb_detect_feed(&f, out, 8);
                fired_first += (int)n;
            }
            CHECK(fired_first > 0, "A6: the first flood is a finding");
            int fired_trickle = 0;
            for (int i = 0; i < 7; i++) {
                t = 502000u + (uint32_t)i * 9000u;
                frame(&f, HB_FR_DEAUTH, "", HB_SEC_WPA2, 0, 0, HB_PMF_NONE, 1, 6, t);
                f.reason = 7;
                n = hb_detect_feed(&f, out, 8);
                fired_trickle += (int)n;
            }
            CHECK(fired_trickle == 0, "A6: a trickle under the threshold is not a finding of its own");
            CHECK(hb_detect_deauth_sev(z, t) == HB_SEV_ALERT,
                  "A6: and it holds the severity, so the page is not quiet during an attack");
            int fired_second = 0;
            for (int i = 0; i < 20; i++) {
                frame(&f, HB_FR_DEAUTH, "", HB_SEC_WPA2, 0, 0, HB_PMF_NONE, 1, 6,
                      t + 2000u + (uint32_t)i * 100u);
                f.reason = 7;
                n = hb_detect_feed(&f, out, 8);
                fired_second += (int)n;
            }
            CHECK(fired_second > 0, "A6: a second flood after the trickle is a second finding");
        }
    }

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

    // --- R4d KARMA/MANA: one BSSID answering for many names -----------------
    // The two cases are a pair on purpose: the first alone passes if the count is taken per SSID instead of per
    // BSSID, and the second is the dense neighbourhood that must never be called an attack.
    hb_detect_reset();
    size_t karma = 0;
    for (int i = 0; i < 5; i++) {
        snprintf(name, sizeof(name), "karma-%d", i);
        beacon_at(name, HB_SEC_WPA2, 0, 0, 9, 6, 1000u + (uint32_t)i * 100u, out, &n);
        for (size_t k = 0; k < n; k++) if (out[k].rule == HB_RULE_TWIN_MANY_SSID) karma++;
    }
    CHECK(karma == 1, "R4d: five names from one BSSID fires once");
    hb_detect_reset();
    size_t dense = 0;
    for (int i = 0; i < 5; i++) {
        snprintf(name, sizeof(name), "dense-%d", i);
        beacon_at(name, HB_SEC_WPA2, 0, 0, (uint8_t)(20 + i), 6, 1000u + (uint32_t)i * 100u, out, &n);
        for (size_t k = 0; k < n; k++) if (out[k].rule == HB_RULE_TWIN_MANY_SSID) dense++;
    }
    CHECK(dense == 0, "R4d: five names from five BSSIDs is a dense neighbourhood, not KARMA");

    // --- R6 FAKE AP STORM: many new addresses in one window, split by the local bit ---------
    // Six cases, and the pairs matter: local versus global is the difference between an attack tool and a dense
    // neighbourhood, the threshold case is what keeps "20" from being a number nobody can check, and the dedupe and
    // window cases are the two ways a count of "new" goes wrong without anything looking broken.
    {
        hb_frame_t sf;
        uint8_t mac[6];
        // 20 locally administered addresses inside 15 s.
        hb_detect_reset();
        size_t storm = 0;
        for (int i = 0; i < 20; i++) {
            memset(mac, 0x02, 6); mac[4] = (uint8_t)i; mac[5] = (uint8_t)(0x40 + i);
            memset(&sf, 0, sizeof sf);
            sf.type = HB_FR_BEACON; sf.sec = HB_SEC_WPA2; sf.chan = 6; sf.ts_ms = 1000u + (uint32_t)i * 100u;
            sf.ssid_len = (uint8_t)snprintf(sf.ssid, sizeof sf.ssid, "storm-%d", i % 4);
            memcpy(sf.bssid, mac, 6); memcpy(sf.src, mac, 6);
            n = hb_detect_feed(&sf, out, 8);
            for (size_t k = 0; k < n; k++) if (out[k].rule == HB_RULE_STORM) storm++;
        }
        CHECK(storm == 1, "R6: 20 new local addresses in 15 s fires once");

        // The same count with global addresses is a dense neighbourhood, and must never say storm.
        hb_detect_reset();
        size_t dense_ok = 0, storm_bad = 0;
        for (int i = 0; i < 20; i++) {
            memset(mac, 0x10, 6); mac[4] = (uint8_t)i; mac[5] = (uint8_t)(0x40 + i);
            memset(&sf, 0, sizeof sf);
            sf.type = HB_FR_BEACON; sf.sec = HB_SEC_WPA2; sf.chan = 6; sf.ts_ms = 1000u + (uint32_t)i * 100u;
            sf.ssid_len = (uint8_t)snprintf(sf.ssid, sizeof sf.ssid, "dense-%d", i);
            memcpy(sf.bssid, mac, 6); memcpy(sf.src, mac, 6);
            n = hb_detect_feed(&sf, out, 8);
            for (size_t k = 0; k < n; k++) {
                if (out[k].rule == HB_RULE_STORM_DENSE) dense_ok++;
                if (out[k].rule == HB_RULE_STORM) storm_bad++;
            }
        }
        CHECK(dense_ok == 1 && storm_bad == 0, "R6: 20 new global addresses is unusually dense, not a storm");

        // 19 is below the count, and a threshold that fires at 19 is a threshold nobody wrote down.
        hb_detect_reset();
        storm = 0;
        for (int i = 0; i < 19; i++) {
            memset(mac, 0x02, 6); mac[4] = (uint8_t)i; mac[5] = (uint8_t)(0x40 + i);
            memset(&sf, 0, sizeof sf);
            sf.type = HB_FR_BEACON; sf.sec = HB_SEC_WPA2; sf.chan = 6; sf.ts_ms = 1000u + (uint32_t)i * 100u;
            sf.ssid_len = (uint8_t)snprintf(sf.ssid, sizeof sf.ssid, "few-%d", i);
            memcpy(sf.bssid, mac, 6); memcpy(sf.src, mac, 6);
            n = hb_detect_feed(&sf, out, 8);
            for (size_t k = 0; k < n; k++) if (out[k].rule == HB_RULE_STORM) storm++;
        }
        CHECK(storm == 0, "R6: 19 new addresses does not fire");

        // One address beaconing thirty times is one address, not thirty.
        hb_detect_reset();
        storm = 0;
        for (int i = 0; i < 30; i++) {
            memset(mac, 0x02, 6); mac[5] = 0x40;
            memset(&sf, 0, sizeof sf);
            sf.type = HB_FR_BEACON; sf.sec = HB_SEC_WPA2; sf.chan = 6; sf.ts_ms = 1000u + (uint32_t)i * 100u;
            sf.ssid_len = (uint8_t)snprintf(sf.ssid, sizeof sf.ssid, "one");
            memcpy(sf.bssid, mac, 6); memcpy(sf.src, mac, 6);
            n = hb_detect_feed(&sf, out, 8);
            for (size_t k = 0; k < n; k++) if (out[k].rule == HB_RULE_STORM) storm++;
        }
        CHECK(storm == 0, "R6: one address beaconing thirty times does not fire");

        // The same 20 addresses spread over 40 s are not a storm inside a 15 s window.
        hb_detect_reset();
        storm = 0;
        for (int i = 0; i < 20; i++) {
            memset(mac, 0x02, 6); mac[4] = (uint8_t)i; mac[5] = (uint8_t)(0x40 + i);
            memset(&sf, 0, sizeof sf);
            sf.type = HB_FR_BEACON; sf.sec = HB_SEC_WPA2; sf.chan = 6; sf.ts_ms = 1000u + (uint32_t)i * 2000u;
            sf.ssid_len = (uint8_t)snprintf(sf.ssid, sizeof sf.ssid, "slow-%d", i);
            memcpy(sf.bssid, mac, 6); memcpy(sf.src, mac, 6);
            n = hb_detect_feed(&sf, out, 8);
            for (size_t k = 0; k < n; k++) if (out[k].rule == HB_RULE_STORM) storm++;
        }
        CHECK(storm == 0, "R6: 20 new addresses over 40 s does not fire");

        // A storm fires once, not once per beacon after it.
        hb_detect_reset();
        storm = 0;
        for (int i = 0; i < 40; i++) {
            memset(mac, 0x02, 6); mac[4] = (uint8_t)(i % 20); mac[5] = (uint8_t)(0x40 + (i % 20));
            memset(&sf, 0, sizeof sf);
            sf.type = HB_FR_BEACON; sf.sec = HB_SEC_WPA2; sf.chan = 6; sf.ts_ms = 1000u + (uint32_t)i * 100u;
            sf.ssid_len = (uint8_t)snprintf(sf.ssid, sizeof sf.ssid, "loop-%d", i % 20);
            memcpy(sf.bssid, mac, 6); memcpy(sf.src, mac, 6);
            n = hb_detect_feed(&sf, out, 8);
            for (size_t k = 0; k < n; k++) if (out[k].rule == HB_RULE_STORM) storm++;
        }
        CHECK(storm == 1, "R6: a storm fires once while it lasts");
    }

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
    /* Q357: the forget and the list, so "mark a network known" has a way back and a way to be read. Both
     * directions of the forget are measured: an entry that is there goes, one that is not says so. */
    {
        hb_baseline_entry_t e[8];
        const uint8_t any[6] = { 0x02, 0x00, 0x00, 0x00, 0x00, 0x01 };
        const size_t before = hb_detect_baseline_count();
        CHECK(hb_detect_baseline_add("throwaway", HB_CLASS_OPEN, any), "R4d: a second entry for the forget test");
        CHECK(hb_detect_baseline_list(e, 8) == before + 1, "R4e: the list returns every entry");
        CHECK(hb_detect_baseline_forget("nosuchnet") == false, "R4f: forgetting a network that is not there says so");
        CHECK(hb_detect_baseline_forget("throwaway"), "R4g: forgetting a network that is there succeeds");
        CHECK(hb_detect_baseline_count() == before, "R4h: the count is back to what it was");
        CHECK(hb_detect_baseline_list(e, 1) == 1, "R4i: a short buffer lists what fits and no more");
        CHECK(strcmp(e[0].ssid, "myhome") == 0, "R4j: the list carries the SSID, and the removal left no gap");
    }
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

    // --- the shipped path: raw frames, parsed by the engine --------------------
    // Everything above feeds hb_frame_t structs, which the app never builds. These
    // vectors build the bytes the radio hands over, so the parser that runs on the
    // device is the one under test (Q14).
    {
        uint8_t fr[96];
        // beacon: fc, dur, addr1 broadcast, addr2/addr3 the BSSID, seq, timestamp,
        // interval, capability, then the SSID element.
        const uint8_t bssA[6] = {0x02,0,0,0,0,0x0A};
        const uint8_t bssB[6] = {0x02,0,0,0,0,0x0B};
        hb_detect_reset();
        hb_detect_baseline_add("myhome", HB_CLASS_WPA2_PSK, bssA);

        memset(fr, 0, sizeof fr);
        fr[0] = 0x80;                                  // beacon
        memset(&fr[4], 0xFF, 6);                       // addr1
        memcpy(&fr[10], bssB, 6);                      // addr2
        memcpy(&fr[16], bssB, 6);                      // addr3
        size_t at = 36;
        fr[at++] = 0;                                  // SSID element
        fr[at++] = 6;
        memcpy(&fr[at], "myhome", 6);
        at += 6;
        hb_finding_t raw[4];
        // The twin rules compare two sightings of one SSID from two BSSIDs, so both
        // have to be heard: the first from the baseline BSSID, then the second twice
        // (the rule records a BSSID before it can call it the other one).
        uint8_t frA[96];
        memcpy(frA, fr, at);
        memcpy(&frA[10], bssA, 6);
        memcpy(&frA[16], bssA, 6);
        (void)hb_detect_feed_raw(frA, at, -50, 6, 900u, raw, 4);
        size_t rn = hb_detect_feed_raw(fr, at, -50, 6, 1000u, raw, 4);
        int twin_seen = 0;
        for (size_t k = 0; k < rn; k++)
            if (raw[k].rule == HB_RULE_TWIN_BSSID) twin_seen = 1;
        CHECK(twin_seen, "raw: a beacon with a baseline SSID from a second BSSID fires R4a");

        // A deauth frame parses to a deauth and produces no finding on its own: the
        // rule is a rate over a window, not a verdict on one frame.
        memset(fr, 0, sizeof fr);
        fr[0] = 0xC0;
        memcpy(&fr[10], bssB, 6);
        memcpy(&fr[16], bssB, 6);
        fr[24] = 7;                                    // reason code
        rn = hb_detect_feed_raw(fr, 26, -50, 6, 1100u, raw, 4);
        CHECK(rn == 0, "raw: one deauth is a frame, not a finding");

        // C38: a deauth flood is classified by address 1 and by the Protected Frame bit, and the finding carries
        // both. Broadcast is all ones; a targeted burst names one client; a protected burst is an attempt clients on
        // an 802.11w network ignore, which is a different sentence from one that worked.
        hb_detect_reset();
        static const uint8_t tx[6] = { 0x02, 0x11, 0x22, 0x33, 0x44, 0x55 };
        for (int i = 0; i < 8; i++) {
            uint8_t d[26];
            memset(d, 0, sizeof d);
            d[0] = 0xC0;                                // deauth
            memset(&d[4], 0xFF, 6);                     // address 1: broadcast
            memcpy(&d[10], tx, 6);                      // address 2: the transmitter
            memcpy(&d[16], bssB, 6);                    // address 3: the BSS
            d[24] = 7;                                  // reason code
            rn = hb_detect_feed_raw(d, 26, -50, 6, 2000u + (uint32_t)i * 100u, raw, 4);
            for (size_t k = 0; k < rn; k++) {
                if (raw[k].rule != HB_RULE_DEAUTH) continue;
                int all_ones = 1, same_tx = 1;
                for (int b = 0; b < 6; b++) {
                    if (raw[k].dst[b] != 0xFF) all_ones = 0;
                    if (raw[k].src[b] != tx[b]) same_tx = 0;
                }
                CHECK(all_ones, "C38: a broadcast deauth carries address 1 as the destination");
                CHECK(same_tx, "C38: the finding names the transmitter, not the BSS");
                CHECK(raw[k].reason_top[0] == 7, "C38: the finding carries the reason code");
                CHECK(!raw[k].protected_frame, "C38: an unprotected burst is not marked protected");
            }
        }

        // The same burst with the Protected Frame bit set reads as protected: the clients ignore it, and a page that
        // said it disconnected them would be reporting a different event.
        hb_detect_reset();
        for (int i = 0; i < 8; i++) {
            uint8_t d[26];
            memset(d, 0, sizeof d);
            d[0] = 0xC0;
            d[1] = 0x40;                                // the Protected Frame bit in the second octet
            memset(&d[4], 0xFF, 6);
            memcpy(&d[10], tx, 6);
            memcpy(&d[16], bssB, 6);
            d[24] = 7;
            rn = hb_detect_feed_raw(d, 26, -50, 6, 4000u + (uint32_t)i * 100u, raw, 4);
            for (size_t k = 0; k < rn; k++)
                if (raw[k].rule == HB_RULE_DEAUTH)
                    CHECK(raw[k].protected_frame, "C38: a protected burst is marked protected");
        }

        // A frame whose element declares more bytes than the frame holds must stop
        // the walk, not read past it.
        memset(fr, 0, sizeof fr);
        fr[0] = 0x80;
        memset(&fr[4], 0xFF, 6);
        memcpy(&fr[10], bssB, 6);
        memcpy(&fr[16], bssB, 6);
        fr[36] = 0;                                    // SSID element...
        fr[37] = 60;                                   // ...claiming 60 bytes of a 40 byte frame
        rn = hb_detect_feed_raw(fr, 40, -50, 6, 1200u, raw, 4);
        CHECK(rn == 0, "raw: an element that overruns the frame is not read");

        // Too short to be a frame at all.
        CHECK(hb_detect_feed_raw(fr, 10, -50, 6, 1300u, raw, 4) == 0, "raw: a 10 byte frame is refused");
    }

    /* --- retained findings: the mirror keeps what it decided (QAR-H07) -------
     * A finding used to live only in the caller's buffer. The engine now
     * retains the newest findings, counts by rule, and counts overwrites. */
    {
        hb_detect_reset();
        hb_finding_t last = {0};
        for (int i = 0; i < 150; i++) {
            frame(&f, HB_FR_PROBE_REQ, "", HB_SEC_OPEN, 0, 0, HB_PMF_NONE,
                  (uint8_t)(i & 0xff), 6, 1000u + (uint32_t)i * 10u);
            n = hb_detect_feed(&f, out, 8);
            if (n) last = out[0];
        }
        /* The store lives in hb_findings now (Q418): the engine returns what it decided and the app keeps it, so the
         * totals, the per-rule counts, the retained list and the drop count are asserted on that API by
         * host/tests/test_findings.c. What belongs to the engine here is that the finding it returns carries the rule
         * and the channel it was heard on. */
        CHECK(last.rule == HB_RULE_PROBE && last.chan == 6,
              "the returned finding carries the rule and the channel it was heard on");
    }

    /* Raw probe requests reach the engine: the shipped path parses subtype 4,
     * which the app used to return before feeding (QAR-H07). */
    {
        hb_detect_reset();
        uint8_t fr[40];
        memset(fr, 0, sizeof fr);
        fr[0] = 0x40;                                  /* probe request */
        memset(&fr[4], 0xFF, 6);
        fr[10] = 0x02;                                 /* transmitter */
        memset(&fr[16], 0xFF, 6);                      /* broadcast BSSID */
        size_t rn = 0;
        int fired = 0;
        for (int i = 0; i < 150; i++) {
            rn = hb_detect_feed_raw(fr, 24, -50, 11, 1000u + (uint32_t)i * 10u, out, 8);
            if (rn) fired++;
        }
        CHECK(fired == 1, "raw probe: a burst through the parser fires R3 once");
        CHECK(rn == 0 || out[0].chan == 11,
              "raw probe: the finding carries the swept channel");
    }


    /* --- RSN truth in the shipped raw path -----------------------------------
     * Enterprise must not collapse to PSK, SAE alone is not transition, and
     * a privacy-bit beacon without RSN is WEP rather than open. */
    {
        hb_rsn_info_t info;
        memset(&info, 0, sizeof info);
        info.sae = true; info.pmf_required = true;
        CHECK(hb_sec_class_of_rsn(&info, false) == HB_CLASS_WPA3_PSK,
              "rsn class: SAE alone is WPA3-PSK");
        info.transition = true; info.psk = true;
        CHECK(hb_sec_class_of_rsn(&info, false) == HB_CLASS_WPA3_PSK_TRANS,
              "rsn class: SAE plus PSK is transition");
        CHECK(hb_sec_class_of_rsn(NULL, true) == HB_CLASS_WEP,
              "rsn class: privacy without RSN is WEP");
        CHECK(hb_sec_class_of_rsn(NULL, false) == HB_CLASS_OPEN,
              "rsn class: no privacy and no RSN is open");

        const uint8_t ent_bss[6] = {0x02,0,0,0,0,0x21};
        const uint8_t psk_bss[6] = {0x02,0,0,0,0,0x22};
        uint8_t fr[96];
        hb_detect_reset();
        size_t fl = raw_beacon(fr, "corpnet", ent_bss, 1, true, false);
        (void)hb_detect_feed_raw(fr, fl, -50, 6, 1000u, out, 8);
        fl = raw_beacon(fr, "corpnet", psk_bss, 2, true, false);
        n = hb_detect_feed_raw(fr, fl, -50, 6, 2000u, out, 8);
        int twin_sec = 0;
        for (size_t k = 0; k < n; k++)
            if (out[k].rule == HB_RULE_TWIN_SEC) twin_sec = 1;
        CHECK(twin_sec, "raw rsn: enterprise beside PSK fires twin-security");
    }

    /* PMF correlation: the deauth frame carries no PMF policy, so the engine
     * uses the beacon it heard from the same BSSID. */
    {
        const uint8_t pmf_bss[6] = {0x02,0,0,0,0,0x31};
        uint8_t fr[96];
        hb_detect_reset();
        size_t fl = raw_beacon(fr, "pmfnet", pmf_bss, 8, true, true);
        (void)hb_detect_feed_raw(fr, fl, -50, 11, 1000u, out, 8);
        memset(fr, 0, sizeof fr);
        fr[0] = 0xC0;
        memcpy(&fr[10], pmf_bss, 6);
        memcpy(&fr[16], pmf_bss, 6);
        fr[24] = 7;
        size_t found = 0;
        hb_finding_t last = {0};
        for (int i = 0; i < 20; i++) {
            const size_t r = hb_detect_feed_raw(fr, 26, -50, 11, 2000u + (uint32_t)i * 100u, out, 8);
            found += r;
            if (r) last = out[0];
        }
        CHECK(found >= 1 && last.blind && last.conf == HB_CONF_NONE,
              "raw pmf: deauth on a PMF-required BSSID is blind, no confidence");
    }

    /* Re-arm after expiry and across the millisecond wrap. */
    {
        hb_detect_reset();
        int deauth_fired = 0;
        for (int burst = 0; burst < 2; burst++) {
            const uint32_t base = burst ? 40000u : 1000u;
            for (int i = 0; i < 20; i++) {
                frame(&f, HB_FR_DEAUTH, "", HB_SEC_WPA2, 0, 0, HB_PMF_NONE, 4, 6,
                      base + (uint32_t)i * 100u);
                f.reason = 7;
                if (hb_detect_feed(&f, out, 8)) deauth_fired++;
            }
        }
        CHECK(deauth_fired == 4,
              "rearm: watch and alert fire again for a second deauth burst after expiry");

        hb_detect_reset();
        const uint32_t wrap_base = UINT32_MAX - 500u;
        int wrap_fired = 0;
        for (int i = 0; i < 150; i++) {
            frame(&f, HB_FR_PROBE_REQ, "", HB_SEC_OPEN, 0, 0, HB_PMF_NONE,
                  (uint8_t)i, 1, wrap_base + (uint32_t)i * 10u);
            if (hb_detect_feed(&f, out, 8)) wrap_fired++;
        }
        CHECK(wrap_fired == 1, "wrap: probe burst across millisecond wrap fires once");
    }

    /* Baseline re-mark updates one entry instead of consuming the table. */
    {
        hb_detect_reset();
        const uint8_t b1[6] = {0x02,0,0,0,0,0x41};
        const uint8_t b2[6] = {0x02,0,0,0,0,0x42};
        CHECK(hb_detect_baseline_add("known", HB_CLASS_WPA2_PSK, b1),
              "baseline update: first mark accepted");
        CHECK(hb_detect_baseline_add("known", HB_CLASS_WPA3_PSK, b2),
              "baseline update: re-mark accepted");
        hb_baseline_entry_t e[4];
        CHECK(hb_detect_baseline_count() == 1 &&
              hb_detect_baseline_list(e, 4) == 1 &&
              e[0].sec == HB_CLASS_WPA3_PSK && e[0].bssid[5] == 0x42,
              "baseline update: one entry carries the newest class and BSSID");
        CHECK(!hb_detect_baseline_add("", HB_CLASS_OPEN, b1),
              "baseline update: unnamed network refused");
    }

    /* The bounded findings record and its formatter went with the duplicate store: hb_detect_findings_format() had no
     * successor, so its assertions die with it rather than being ported to an API that does not print findings. What
     * the store does print is the defence page's own rows, and those are frames. */


    /* Review fixes: deauth table ages, twin masking, baseline validation. */
    {
        hb_detect_reset();
        for (int b = 0; b < 24; b++) {
            frame(&f, HB_FR_DEAUTH, "", HB_SEC_WPA2, 0, 0, HB_PMF_NONE,
                  (uint8_t)(0x30 + b), 6, 1000u);
            f.reason = 7;
            (void)hb_detect_feed(&f, out, 8);
        }
        size_t found = 0;
        for (int i = 0; i < 25; i++) {
            frame(&f, HB_FR_DEAUTH, "", HB_SEC_WPA2, 0, 0, HB_PMF_NONE,
                  0x7f, 6, 60000u + (uint32_t)i * 100u);
            f.reason = 7;
            found += hb_detect_feed(&f, out, 8);
        }
        CHECK(found >= 1, "deauth table: a 25th BSSID still fires after 24 one-offs");

        hb_detect_reset();
        beacon_at("mask", HB_SEC_WPA2, 0, 0, 1, 6, 1000u, out, &n);
        beacon_at("mask", HB_SEC_OPEN, 0, 0, 2, 6, 2000u, out, &n);
        beacon_at("mask", HB_SEC_WPA2, 0, 0, 3, 6, 3000u, out, &n);
        int twin_sec2 = 0;
        for (size_t k = 0; k < n; k++)
            if (out[k].rule == HB_RULE_TWIN_SEC) twin_sec2 = 1;
        CHECK(twin_sec2, "twin: first matching BSSID does not mask an open one");

        const uint8_t bb[6] = {0x02,0,0,0,0,0x51};
        CHECK(!hb_detect_baseline_add("x", 200, bb),
              "baseline: invalid class refused");
        CHECK(!hb_detect_baseline_add("x", HB_CLASS_OPEN, NULL),
              "baseline: NULL BSSID refused");
        CHECK(!hb_detect_baseline_add("123456789012345678901234567890123",
                                      HB_CLASS_OPEN, bb),
              "baseline: over-long SSID refused, not truncated");
        CHECK(hb_detect_feed_raw((const uint8_t *)"\x80", 1, -50, 6, 1000u, out, 8) == 0,
              "raw: truncated beacon refused");
    }

    printf("test_detect: %d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
