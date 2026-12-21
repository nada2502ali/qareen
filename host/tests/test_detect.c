// deps: ../../components/qareen/src/core/hb_detect.c ../../components/qareen/src/core/hb_rsn.c ../../components/qareen/src/core/hb_log.c ../tests/stub_hal.c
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

    // --- R1 across the millisecond wrap (Q362 closed) ------------------------------
    // The counter is 32 bits and wraps every 49.7 days. Four deauths twenty seconds apart never make a burst
    // of five in ten seconds, so the pre-wrap ring is quiet; the frame just after the wrap is one event. The
    // defect this pins: the old cutoff was 0 whenever the stamp was smaller than the window - the first ten
    // seconds after boot and just after the wrap - so the scan never stopped, the four old frames counted as
    // fresh, and the fifth frame fired a watch on a burst that had not happened.
    hb_detect_reset();
    for (int i = 0; i < 4; i++) {
        frame(&f, HB_FR_DEAUTH, "", HB_SEC_WPA2, 0, 0, HB_PMF_NONE, 3, 6,
              0xFFF00000u + (uint32_t)i * 20000u);
        f.reason = 7;
        n = hb_detect_feed(&f, out, 8);
        CHECK(n == 0, "R1 wrap: four frames twenty seconds apart are not a burst");
    }
    frame(&f, HB_FR_DEAUTH, "", HB_SEC_WPA2, 0, 0, HB_PMF_NONE, 3, 6, 50u);
    f.reason = 7;
    n = hb_detect_feed(&f, out, 8);
    CHECK(n == 0, "R1 wrap: a burst from before the millisecond wrap is not a burst after it");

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

    printf("%d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
