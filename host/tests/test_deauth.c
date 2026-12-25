// deps: ../../components/qareen/src/core/hb_deauth.c
// caps: C38 — the window and the state this suite drives are the ones the page draws.
// A1 DEAUTH WATCH: the window and the three states, driven with synthetic frames and a synthetic clock.
// The first case is UNMEASURED on purpose: zero frames drawn as quiet is the failure this module exists to prevent,
// and a suite that only ever sees a flood cannot tell the two apart.

#include "hb_deauth.h"
#include <stdio.h>
#include <string.h>
#include <stdint.h>

static int s_fail, s_pass;

static void check(const char *name, int ok)
{
    if (ok) { s_pass++; return; }
    s_fail++;
    printf("  FAIL %s\n", name);
}

/* Every case goes in through the entry point the device uses: the frame is serialised to the bytes the callback gets,
 * so the suite cannot pass through a way in that the firmware does not have. */
static void feed(hb_deauth_t *w, hb_frame_t f, uint32_t ts)
{
    uint8_t b[26];
    memset(b, 0, sizeof b);
    uint16_t fc = (uint16_t)((f.type == HB_FR_DEAUTH ? 12u : 10u) << 4);
    if (f.protected_frame) fc |= 0x4000u;
    b[0] = (uint8_t)(fc & 0xFF);
    b[1] = (uint8_t)(fc >> 8);
    memcpy(b + 4, f.dst, 6);
    memcpy(b + 10, f.src, 6);
    memcpy(b + 16, f.bssid, 6);
    b[24] = f.reason;
    hb_deauth_frame_raw(w, b, sizeof b, ts);
}

static hb_frame_t deauth(uint8_t reason, int broadcast, int prot)
{
    hb_frame_t f;
    memset(&f, 0, sizeof f);
    f.type = HB_FR_DEAUTH;
    f.reason = reason;
    f.protected_frame = prot ? true : false;
    memset(f.bssid, 0x02, 6);
    memset(f.src, 0x02, 6);
    memset(f.dst, broadcast ? 0xFF : 0x11, 6);
    f.chan = 6;
    return f;
}


/* A management frame as the callback sees it: frame control, the three addresses, and a reason code at 24. */
static void raw_frame(uint8_t *b, uint8_t sub, uint8_t reason, int prot, int broadcast, size_t len)
{
    memset(b, 0, len);
    uint16_t fc = (uint16_t)(sub << 4);
    if (prot) fc |= 0x4000u;
    b[0] = (uint8_t)(fc & 0xFF);
    b[1] = (uint8_t)(fc >> 8);
    if (len >= 22) {
        memset(b + 4, broadcast ? 0xFF : 0x11, 6);
        memset(b + 10, 0x02, 6);
        memset(b + 16, 0x02, 6);
    }
    if (len > 24) b[24] = reason;
}

int main(void)
{
    char s[160];
    hb_deauth_t w;

    /* 1. The case the module exists for: the lease is held, the window has run, no frame arrived. */
    hb_deauth_init(&w, 6, 0);
    hb_deauth_lease(&w, 0);
    hb_deauth_tick(&w, 20000);
    check("a window with no frames is UNMEASURED, not quiet", hb_deauth_state(&w, 20000) == HB_DEAUTH_UNMEASURED);
    check("the sentence says how long it has been listening", hb_deauth_sentence(&w, 20000, s, sizeof s) > 0 &&
          strstr(s, "no frame in 20 s on channel 6") && strstr(s, "not the same as quiet"));
    check("UNMEASURED supports no severity", hb_deauth_held(&w, 20000) == HB_SEV_NONE);

    /* 2. One frame, and the state is listening rather than measured-quiet. */
    feed(&w, deauth(7, 1, 0), 20000);
    check("one frame makes it LISTENING", hb_deauth_state(&w, 20000) == HB_DEAUTH_LISTENING);
    check("the listening sentence names the channel and the band it covers",
          hb_deauth_sentence(&w, 20000, s, sizeof s) > 0 && strstr(s, "channel 6, 2.4 GHz only"));

    /* 3. Before the window has run, nothing has been measured either way: it is LISTENING, not UNMEASURED. */
    hb_deauth_init(&w, 6, 0);
    hb_deauth_lease(&w, 0);
    check("a window that has not run yet is LISTENING, not UNMEASURED", hb_deauth_state(&w, 5000) == HB_DEAUTH_LISTENING);

    /* 4. A burst holds its severity through a page refresh, and lets go when the burst leaves the window. */
    hb_deauth_init(&w, 6, 0);
    hb_deauth_lease(&w, 0);
    for (int i = 0; i < 6; i++) feed(&w, deauth(7, 1, 0), 1000 + (uint32_t)i * 100);
    check("six frames in one second reach WATCH", hb_deauth_held(&w, 1600) == HB_SEV_WATCH);
    check("a refresh while the flood continues still reads WATCH", hb_deauth_held(&w, 1900) == HB_SEV_WATCH);
    check("six seconds after the burst, with the burst still in the window, the severity still reads WATCH",
          hb_deauth_held(&w, 6000) == HB_SEV_WATCH);
    check("the held severity lets go only when the burst leaves the window", hb_deauth_held(&w, 25000) == HB_SEV_NONE);
    check("and the state is then UNMEASURED again", hb_deauth_state(&w, 25000) == HB_DEAUTH_UNMEASURED);

    /* 5. A tool's rate is ALERT, not WATCH. */
    hb_deauth_init(&w, 6, 0);
    hb_deauth_lease(&w, 0);
    for (int i = 0; i < 20; i++) feed(&w, deauth(7, 1, 0), 1000 + (uint32_t)i * 50);
    check("twenty frames in a second reach ALERT", hb_deauth_held(&w, 1900) == HB_SEV_ALERT);

    /* 6. Broadcast and targeted are counted apart, because the first thing a person asks is which client. */
    hb_deauth_init(&w, 6, 0);
    hb_deauth_lease(&w, 0);
    for (int i = 0; i < 3; i++) feed(&w, deauth(7, 1, 0), 1000 + (uint32_t)i * 10);
    for (int i = 0; i < 2; i++) feed(&w, deauth(7, 0, 0), 1000 + (uint32_t)i * 10);
    check("three broadcast and two targeted are counted as three and two",
          hb_deauth_count_bcast(&w, 1500) == 3 && hb_deauth_count_target(&w, 1500) == 2);

    /* 7. A protected burst is counted, and counted apart: an attempt clients ignore is still an attempt. */
    hb_deauth_init(&w, 6, 0);
    hb_deauth_lease(&w, 0);
    for (int i = 0; i < 2; i++) feed(&w, deauth(7, 1, 1), 1000 + (uint32_t)i * 10);
    check("a protected burst is counted and flagged",
          hb_deauth_count(&w, 1500) == 2 && hb_deauth_count_prot(&w, 1500) == 2);

    /* 8. A disassociation is a disassociation: its reason code is a different code space. */
    hb_deauth_init(&w, 6, 0);
    hb_deauth_lease(&w, 0);
    {
        hb_frame_t f = deauth(8, 1, 0);
        f.type = HB_FR_DISASSOC;
        feed(&w, f, 1000);
    }
    check("a disassociation counts in the window but not in the deauth count",
          hb_deauth_count(&w, 1000) == 1 && hb_deauth_count_deauth(&w, 1000) == 0);

    /* 9. The dominant reason is the one the page names. */
    hb_deauth_init(&w, 6, 0);
    hb_deauth_lease(&w, 0);
    for (int i = 0; i < 3; i++) feed(&w, deauth(7, 1, 0), 1000 + (uint32_t)i * 10);
    feed(&w, deauth(1, 1, 0), 1040);
    {
        uint8_t code = 0; uint32_t n = 0;
        check("the top reason is the most frequent one",
              hb_deauth_reason_top(&w, 1500, &code, &n) && code == 7 && n == 3);
    }

    /* 10. More transmitters than the list holds is stated, not truncated silently. */
    hb_deauth_init(&w, 6, 0);
    hb_deauth_lease(&w, 0);
    for (int i = 0; i < 10; i++) {
        hb_frame_t f = deauth(7, 1, 0);
        memset(f.src, 0x30 + i, 6);
        feed(&w, f, 1000 + (uint32_t)i * 10);
    }
    check("ten transmitters past a list of eight are counted as two dropped",
          hb_deauth_tx_dropped(&w) == 2 && hb_deauth_count(&w, 1500) == 10);

    /* 11. A refused lease is a state of its own, and it names the holder. */
    hb_deauth_init(&w, 6, 0);
    hb_deauth_refuse(&w, "mission");
    check("a refused lease is REFUSED", hb_deauth_state(&w, 1000) == HB_DEAUTH_REFUSED);
    check("the refused sentence names the holder",
          hb_deauth_sentence(&w, 1000, s, sizeof s) > 0 && strstr(s, "held by mission"));
    hb_deauth_lease(&w, 1000);
    check("taking the lease clears the refusal", hb_deauth_state(&w, 1000) == HB_DEAUTH_LISTENING);

    /* 12. A frame that is neither deauth nor disassoc is ignored, not counted as silence. */
    hb_deauth_init(&w, 6, 0);
    hb_deauth_lease(&w, 0);
    {
        uint8_t b[40];
        raw_frame(b, 8, 0, 0, 1, 40);   /* a beacon: the bytes are the only way to say "not a deauth" */
        hb_deauth_frame_raw(&w, b, 40, 20000);
    }
    check("a beacon is not a deauth and does not make the window measured",
          hb_deauth_count(&w, 20000) == 0 && hb_deauth_state(&w, 20000) == HB_DEAUTH_UNMEASURED);

    /* 13. A sentence that would have to be shortened is refused rather than shortened. */
    hb_deauth_init(&w, 6, 0);
    hb_deauth_lease(&w, 0);
    check("a buffer too small for the sentence returns nothing",
          hb_deauth_sentence(&w, 20000, s, 12) == 0);

    /* 14. The raw entry point: the app's callback hands bytes, and the module is the one parser. */
    {
        uint8_t b[40];
        hb_deauth_init(&w, 6, 0);
        hb_deauth_lease(&w, 0);
        raw_frame(b, 12, 7, 0, 1, 26);
        hb_deauth_frame_raw(&w, b, 26, 1000);
        check("a raw deauthentication is counted, broadcast and with its reason",
              hb_deauth_count(&w, 1000) == 1 && hb_deauth_count_bcast(&w, 1000) == 1);
        raw_frame(b, 12, 7, 1, 1, 26);
        hb_deauth_frame_raw(&w, b, 26, 1100);
        check("a raw frame with the Protected Frame bit set is counted and flagged",
              hb_deauth_count(&w, 1100) == 2 && hb_deauth_count_prot(&w, 1100) == 1);
        raw_frame(b, 10, 8, 0, 1, 26);
        hb_deauth_frame_raw(&w, b, 26, 1200);
        check("a raw disassociation counts in the window and not in the deauth count",
              hb_deauth_count(&w, 1200) == 3 && hb_deauth_count_deauth(&w, 1200) == 2);
        raw_frame(b, 12, 7, 0, 1, 24);
        hb_deauth_frame_raw(&w, b, 24, 1300);
        check("a raw frame with no room for its reason code is not counted", hb_deauth_count(&w, 1300) == 3);
        raw_frame(b, 8, 0, 0, 1, 40);
        hb_deauth_frame_raw(&w, b, 40, 1400);
        check("a raw beacon is not this window's frame", hb_deauth_count(&w, 1400) == 3);
        hb_deauth_frame_raw(&w, NULL, 0, 1500);
        check("a null frame changes nothing", hb_deauth_count(&w, 1500) == 3);
    }

    printf("test_deauth: %d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
