// Desktop backend used only by the UI render harness and the host unit tests.
// It is compiled out of the device firmware entirely.
#ifdef HB_HOST_BUILD
#include "hb_hal.h"
#include "../src/core/hb_gate.h"
#include "../src/core/hb_region.h"
#include "hb_board_profile.h"
#include "hb_pn532.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <sys/stat.h>

static hb_board_t s_b;
static hb_module_t s_m[4];

void hb_hal_init(void)
{
    /* The host has no board, so it claims the pins of the profile the firmware
     * would run: the same function the device calls, with the same numbers. The
     * page then shows the board's own refusals - which pin is held and by what -
     * instead of a second, hand-written list that drifted from it (Q82). */
    hb_hal_pin_reset();
    hb_profile_init();
    /* HB_BOARD names the board this run draws, and it is the board every page should report. Without this the
     * active profile stayed the safe one and the input model on the settings page was the host's - "none" on an
     * encoder board. */
    {
        const char *want = getenv("HB_BOARD");
        if (want && want[0]) hb_profile_select(want);
    }
    hb_board_claim_pins(hb_profile_active());
}

const hb_board_t *hb_hal_board(void)
{
    snprintf(s_b.name, sizeof(s_b.name), "ESP32-S3 (host render)");
    /* Q766: this said "field-kit" for every run, so every board-specific frame in the sweep was one board under several
     * names - the board the gate compared a manifest against was never the board HB_BOARD named. The active profile is
     * what hb_hal_init() and hb_profile_select() set from HB_BOARD, and it is what the pages already report. */
    {
        const hb_board_profile_t *act = hb_profile_active();
        snprintf(s_b.profile, sizeof(s_b.profile), "%s", act && act->id ? act->id : "field-kit");
    }
    snprintf(s_b.device_id, sizeof(s_b.device_id), "QR-0A1B2C");
    s_b.known = true;
    return &s_b;
}
bool hb_hal_is_host(void) { return true; }
size_t hb_hal_modules(hb_module_t *out, size_t max)
{
    if (!s_m[0].present) {
        snprintf(s_m[0].id, HB_ID_LEN, "nfc");  snprintf(s_m[0].label, sizeof(s_m[0].label), "PN532 NFC");
        snprintf(s_m[1].id, HB_ID_LEN, "rf");   snprintf(s_m[1].label, sizeof(s_m[1].label), "CC1101 Sub-GHz");
        snprintf(s_m[2].id, HB_ID_LEN, "env2"); snprintf(s_m[2].label, sizeof(s_m[2].label), "SHT3x");
        for (int i = 0; i < 3; i++) s_m[i].present = true;
    }
    size_t n = 3 < max ? 3 : max;
    if (out) memcpy(out, s_m, n * sizeof(hb_module_t));
    return n;
}
hb_result_t hb_hal_rescan(void) { return HB_OK; }
hb_cap_t hb_hal_wifi_state(void) { return HB_CAP_READY; }
// The radio arbiter is the device's own hb_radio.c, compiled into the harness. A
// stubbed "always OK" arbiter made the lifecycle scene's radio assertions vacuous,
// and a capture arbiter that exists only on the device cannot be tested at all.
/* The mode, start and stop calls used to be stubbed here as "always OK, no lease granted". They are the arbiter's
 * own now: hb_radio.c compiles them on the host too, behind the driver seam, so that the gate deciding whether a
 * caller may touch the driver can be held by a suite instead of only by the device (D152). A stub here would answer
 * for a rule this file does not own - and two definitions of the same call is a link error, which is how this was
 * found. */
/* Q853: a scan has to have run before the fixture answers with anything. A stub that hands back six access points
 * before anything scanned produces a state the device cannot reach - a count on a page whose scan was refused - and
 * that is the fifth fixture this project has found fabricating rather than enabling. */
static int s_fake_scanned;
hb_result_t hb_hal_wifi_scan(uint32_t t, size_t *c) { (void)t; s_fake_scanned = 1; if (c) *c = 0; return HB_OK; }
// A fixture for checking the chart, not a simulation mode: the default host path
// has no radio and must show the true empty state, so this only answers when
// HB_FAKE_APS is set in the environment. RSSI varies per call so a signal trace
// drawn from it is a line rather than a bar.
static uint32_t s_fake_tick;
bool hb_hal_simulated(void) { return true; }   // this whole HAL is a fixture
bool hb_hal_strip_tag_hidden(void) { return getenv("HB_STRIP_NO_SIM") != NULL; }
int hb_hal_strip_reserve_px(void)
{
    const char *v = getenv("HB_STRIP_SQUEEZE");
    return v ? atoi(v) : 0;
}
/* A7: the fixture could only ever hold six access points, so a page that printed the rows it drew as the number it
 * found was never contradicted - six is under the table's 24. HB_FAKE_APS_N asks for a table larger than the page can
 * hand over, which is the state a scan in a city reaches and the only state where "found" and "shown" differ. */
static size_t host_fake_ap_count(void)
{
    if (!getenv("HB_FAKE_APS") || !s_fake_scanned) return 0;
    const char *v = getenv("HB_FAKE_APS_N");
    if (v && v[0]) {
        const int n = atoi(v);
        if (n > 0 && n <= 64) return (size_t)n;
    }
    return 6;
}

size_t hb_hal_wifi_found(void) { return host_fake_ap_count(); }

size_t hb_hal_wifi_results(hb_wifi_ap_t *o, size_t m)
{
    if (!o || !m || !getenv("HB_FAKE_APS") || !s_fake_scanned) return 0;
    const size_t asked = host_fake_ap_count();
    if (asked > 6) {
        size_t n = asked > m ? m : asked;
        s_fake_tick++;
        for (size_t i = 0; i < n; i++) {
            memset(&o[i], 0, sizeof o[i]);
            snprintf(o[i].ssid, sizeof o[i].ssid, "net-%02u", (unsigned)(i + 1));
            o[i].channel = (uint8_t)(1 + (i % 13));
            o[i].auth = (uint8_t)(i % 2 ? 3 : 0);
            o[i].rssi = (int8_t)(-40 - (int)(i % 50));
            o[i].bssid[0] = 0x02;
            o[i].bssid[5] = (uint8_t)(0x40 + i);
        }
        return n;
    }
    static const struct { const char *ssid; uint8_t ch, auth; int8_t rssi; } F[] = {
        /* One network named in Arabic, because that is what a scan looks like in most of the world and because the
         * frame that proves the shaping has to come from the product's own list rather than a demo label. The bytes are
         * UTF-8 for "shabaka" (network), written as escapes so this file stays ASCII. */
        { "lab-net", 1, 3, -48 }, { "\xd8\xb4\xd8\xa8\xd9\x83\xd8\xa9", 6, 3, -61 }, { "guest", 1, 0, -72 },
        { "printer", 6, 3, -80 }, { "neighbour-2", 11, 3, -85 }, { "cafe", 9, 0, -90 },
    };
    size_t n = sizeof F / sizeof F[0];
    if (n > m) n = m;
    s_fake_tick++;
    for (size_t i = 0; i < n; i++) {
        memset(&o[i], 0, sizeof o[i]);
        snprintf(o[i].ssid, sizeof o[i].ssid, "%s", F[i].ssid);
        o[i].channel = F[i].ch;
        o[i].auth = F[i].auth;
        o[i].rssi = (int8_t)(F[i].rssi + (int8_t)((s_fake_tick * 7 + i * 13) % 9) - 4);
        o[i].bssid[0] = 0x02;
        o[i].bssid[5] = (uint8_t)(0x10 + i);
    }
    return n;
}
bool hb_hal_ble_present(void) { return true; }
/* A9: the advertising watch on a box with no radio. Three captures, and the third is the one the page exists for:
 *   quiet          a room's ordinary traffic - a handful of phones and buds, six addresses, twelve advertisements in 20 s
 *   spam           a flood: 61 addresses, 240 advertisements in 20 s, every one of them a pairing offer
 *   spam-degraded  the same flood through a radio that was shared and only listening for 8 of the 20 s, so it saw 96 of
 *                  them. The rate over the scanned time is the same 12/s; the rate over the window looks like 4.8/s and
 *                  would keep a page quiet through a flood. That is the case the division exists for. */
hb_result_t hb_hal_ble_watch(void (*cb)(const uint8_t *, uint8_t, int8_t, const uint8_t[6]), uint32_t ms,
                             uint32_t *scanned_ms)
{
    if (scanned_ms) *scanned_ms = 0;
    if (!cb) return HB_ERR;
    const char *mode = getenv("HB_FAKE_BLE");
    if (mode && !strcmp(mode, "refused")) return HB_ERR;
    const bool spam = mode && (!strcmp(mode, "spam") || !strcmp(mode, "spam-degraded"));
    const bool degraded = mode && !strcmp(mode, "spam-degraded");
    /* No capture asked for is the true empty state: the window ran and nothing was in the air. It is a completed
     * window with no advertisement, not a zero-length one - a page handed a window it never listened to would have to
     * guess, and guessing is what this fixture exists to prevent. */
    if (!mode || !strcmp(mode, "silent")) {
        if (scanned_ms) *scanned_ms = ms < 20000u ? ms : 20000u;
        return HB_OK;
    }
    if (!spam && strcmp(mode, "quiet") && strcmp(mode, "other") && strcmp(mode, "tracker") && strcmp(mode, "once"))
        return HB_OK;
    /* The three payload classes, as the bytes an advertisement carries. Each is one AD structure with its length octet. */
    static const uint8_t APPLE[] = { 0x05, 0xFF, 0x4C, 0x00, 0x0F, 0x19, 0x00 };  /* company 0x004C, type 0x0F */
    static const uint8_t FASTPAIR[] = { 0x05, 0x16, 0x2C, 0xFE, 0xAA, 0xBB, 0x00 }; /* service data, UUID 0xFE2C */
    static const uint8_t SWIFT[] = { 0x05, 0xFF, 0x06, 0x00, 0x03, 0x01, 0x00 };    /* company 0x0006 */
    const uint32_t window = 20000;
    uint32_t n_adv = spam ? 240 : 12;
    uint32_t n_addr = spam ? 61 : 6;
    if (degraded) { n_adv = 96; n_addr = 41; }
    for (uint32_t i = 0; i < n_adv; i++) {
        /* One address per sender, held for the whole capture: the first version folded the loop counter into the
         * second byte, so every advertisement came from a new address and the page counted 240 senders where the
         * capture had 61 - the frame said so before I did. */
        uint8_t addr[6] = { (uint8_t)(0x40 + (i % n_addr)), 0x10, 0x11, 0x22, 0x33, 0x44 };
        /* A flood is one class, not three: the published tools pick a payload and send it from every address they
         * rotate. The first version spread the fixture's advertisements across the three classes, so each class ran at
         * a third of the rate and the page drew a quiet room through a flood - the frame caught it. The quiet capture
         * still spreads them, because an ordinary room has all three kinds in it. */
        const uint8_t *payload = spam ? APPLE : (i % 3 == 0) ? APPLE : (i % 3 == 1) ? FASTPAIR : SWIFT;
        cb(payload, (uint8_t)sizeof APPLE, (int8_t)(-60 - (int)(i % 12)), addr);
    }
    if (scanned_ms) *scanned_ms = degraded ? 8000 : (ms < window ? ms : window);
    return HB_OK;
}

hb_result_t hb_hal_ble_scan(uint32_t t, size_t *c)
{
    (void)t;
    if (c) *c = 0;
    /* A6: the refused case. A scan that cannot run must be a state the page draws, not an empty list. */
    if (getenv("HB_FAKE_BLE") && !strcmp(getenv("HB_FAKE_BLE"), "refused")) return HB_ERR;
    return HB_OK;
}
/* The same rule as the Wi-Fi fixture: the default host path has no radio and must show the true empty
 * state, so devices appear only when HB_FAKE_BLE is set. The names are chosen the way a real scan's are -
 * a keyboard, a pair of buds, a phone, a beacon with no name at all - because a list of tidy test names
 * would not tell a reader whether the row shape survives a long name or an empty one. */
size_t hb_hal_ble_results(hb_ble_dev_t *o, size_t m)
{
    if (!o || !m || !getenv("HB_FAKE_BLE")) return 0;
    /* A6: the tracker cases. HB_FAKE_BLE=tracker puts a Find My payload in the air beside three ordinary advertisers,
     * =once puts one there and nothing else, =other puts only advertisers with no tracker signature. The payloads are
     * the bytes a real advertisement carries, so the classifier is exercised on what it will see rather than on a
     * struct filled by hand. */
    const char *mode = getenv("HB_FAKE_BLE");
    if (!strcmp(mode, "tracker") || !strcmp(mode, "once") || !strcmp(mode, "other")) {
        static const struct { const char *name; uint8_t addr[6]; int8_t rssi; uint8_t adv[7]; uint8_t advlen; } T[] = {
            { "",              { 0x4A, 0x11, 0x02, 0x9A, 0x33, 0x01 }, -68, { 0x05, 0xFF, 0x4C, 0x00, 0x12, 0x19, 0x00 }, 6 },
            { "HB-Keyboard",   { 0xC4, 0x7C, 0x8D, 0x11, 0x02, 0x9A }, -52, { 0x05, 0x09, 'K', 'E', 'Y', 'S', 0x00 }, 6 },
            { "Aura-Buds-Pro", { 0x5C, 0xF3, 0x70, 0x8A, 0x44, 0x12 }, -61, { 0x05, 0xFF, 0x4C, 0x00, 0x10, 0x05, 0x00 }, 6 },
            { "Pixel 8 Pro",   { 0x3C, 0x28, 0x6D, 0x00, 0xAF, 0x71 }, -70, { 0x05, 0x09, 'P', 'I', 'X', 'E', 'L' }, 6 },
        };
        size_t n = 0;
        const bool trackers = strcmp(mode, "other") != 0;
        const bool others = strcmp(mode, "once") != 0;
        for (size_t i = 0; i < sizeof T / sizeof T[0] && n < m; i++) {
            const bool is_tracker = i == 0;
            if (is_tracker && !trackers) continue;
            if (!is_tracker && !others) continue;
            memset(&o[n], 0, sizeof o[n]);
            snprintf(o[n].adv.name, sizeof o[n].adv.name, "%s", T[i].name);
            hb_ble_adv_parse(T[i].adv, T[i].advlen, &o[n].adv);
            snprintf(o[n].adv.name, sizeof o[n].adv.name, "%s", T[i].name);
            memcpy(o[n].addr, T[i].addr, 6);
            o[n].rssi = T[i].rssi;
            n++;
        }
        return n;
    }
    static const struct { const char *name; uint8_t addr[6]; int8_t rssi; } D[] = {
        { "HB-Keyboard",     { 0xC4, 0x7C, 0x8D, 0x11, 0x02, 0x9A }, -52 },
        { "Aura-Buds-Pro",   { 0x5C, 0xF3, 0x70, 0x8A, 0x44, 0x12 }, -61 },
        { "Pixel 8 Pro",     { 0x3C, 0x28, 0x6D, 0x00, 0xAF, 0x71 }, -70 },
        { "",                { 0xF1, 0x22, 0x09, 0x4C, 0x8E, 0x03 }, -78 },
        { "ESP32-C6-0A2B1C", { 0x24, 0x6F, 0x28, 0x0A, 0x2B, 0x1C }, -83 },
    };
    size_t n = sizeof D / sizeof D[0];
    if (n > m) n = m;
    for (size_t i = 0; i < n; i++) {
        memset(&o[i], 0, sizeof o[i]);
        snprintf(o[i].adv.name, sizeof o[i].adv.name, "%s", D[i].name);
        memcpy(o[i].addr, D[i].addr, 6);
        o[i].rssi = D[i].rssi;
    }
    return n;
}
hb_result_t hb_hal_gpio_config(int p, bool o) { (void)p; (void)o; return HB_OK; }
hb_result_t hb_hal_gpio_write(int p, int l)
{
    (void)p; (void)l;
    /* A19: a write that fails. The device's can, and the app's proof ignored the answer and judged only the read-back -
     * so a failed write on a pin that already sat at that level read as proved. HB_GPIO_READ_LEVEL gives the pin the
     * level it already had, which is the other half of that state. */
    if (getenv("HB_GPIO_WRITE_FAIL") && strcmp(getenv("HB_GPIO_WRITE_FAIL"), "0") != 0) return HB_ERR_NO_HW;
    return HB_OK;
}
/* A read that fails is a state the product has a screen for ("Read failed: the pin
 * did not answer") and no host scene could produce, so the app that prints it was
 * untestable. HB_GPIO_READ_FAIL=1 makes the fake pin refuse, which is the only way
 * to assert that a failed read never prints a level (Q81). */
hb_result_t hb_hal_gpio_read(int p, int *l)
{
    (void)p;
    if (getenv("HB_GPIO_READ_FAIL")) { if (l) *l = -1; return HB_ERR_NO_HW; }
    /* HB_GPIO_READ_SEQ="1,fail" answers 1 to the first read and refuses the second,
     * which is the only way to assert that a failed read leaves the level row at the
     * value the last good read put there rather than printing the failed read's -1 over
     * it (Q81). */
    static char seq[64];
    static int at;
    static bool loaded;
    if (!loaded) {
        const char *s = getenv("HB_GPIO_READ_SEQ");
        snprintf(seq, sizeof seq, "%s", s ? s : "");
        loaded = true;
    }
    if (seq[0]) {
        char tok[16] = {0};
        int i = 0;
        while (seq[at] && seq[at] != ',' && i < (int)sizeof tok - 1) tok[i++] = seq[at++];
        if (seq[at] == ',') at++;
        if (!strncmp(tok, "fail", 4)) { if (l) *l = -1; return HB_ERR_NO_HW; }
        if (l) *l = atoi(tok);
        return HB_OK;
    }
    const char *lv = getenv("HB_GPIO_READ_LEVEL");
    if (l) *l = lv ? atoi(lv) : 0;
    return HB_OK;
}
/* Q407: capture is held by a lease here too, so the ownership rules the device has are
 * the rules the harness exercises. The name grants nothing; a release for a holder this
 * file never granted is refused before the arbiter is asked. */
#define HB_CAP_HOLDERS 2
typedef struct { char who[HB_ID_LEN]; hb_lease_t lease; bool live; } cap_hold_t;
static cap_hold_t s_cap_hold[HB_CAP_HOLDERS];

static cap_hold_t *cap_hold_find(const char *who)
{
    if (!who) return NULL;
    for (int i = 0; i < HB_CAP_HOLDERS; i++) {
        if (!s_cap_hold[i].live) continue;
        /* A hold whose lease the arbiter no longer recognises (a kill bumped
         * the generation) is stale: it must not resurrect after a rearm and
         * share the promiscuous bit with the new holder. */
        if (!hb_hal_capture_lease_live(&s_cap_hold[i].lease)) {
            s_cap_hold[i].live = false;
            s_cap_hold[i].who[0] = 0;
            continue;
        }
        if (strcmp(s_cap_hold[i].who, who) == 0) return &s_cap_hold[i];
    }
    return NULL;
}

static hb_result_t cap_take(const char *owner)
{
    if (cap_hold_find(owner)) return HB_OK;
    for (int i = 0; i < HB_CAP_HOLDERS; i++) {
        if (s_cap_hold[i].live) continue;
        const hb_result_t r = hb_hal_capture_acquire(owner, &s_cap_hold[i].lease);
        if (r != HB_OK) return r;
        snprintf(s_cap_hold[i].who, sizeof s_cap_hold[i].who, "%s", owner);
        s_cap_hold[i].live = true;
        return HB_OK;
    }
    return HB_ERR_BUSY;
}

static hb_result_t cap_drop(const char *owner)
{
    cap_hold_t *h = cap_hold_find(owner);
    if (!h) return HB_ERR_BUSY;
    const hb_result_t r = hb_hal_capture_release(&h->lease);
    if (r == HB_OK) { h->live = false; h->who[0] = 0; }
    return r;
}

/* The sweep, in the harness: the same rule as the device - the capture holder, and a channel the region allows - so a
 * page that draws "N of M" draws a number this build actually set rather than a fixture. */
static uint8_t s_channel;

/* ---- A synthetic capture: the populated state of the four defence pages (Q881) ---------------------------
 * hb_hal_wifi_promiscuous() used to drop its callback on the floor, so no frame of neighbour, deauth, rogue-ap or
 * storm ever had a row in it: the state a person sees when something is happening had never been photographed on any
 * board, and every "frames read" for those pages was a proof about the empty state. The frames below go through the
 * same callback the radio drives - the app's own frame_cb, then hb_detect_feed_raw, then the rules - so the page draws
 * from the detector's inventory rather than from a number a stub returned. Opt-in with HB_CAPTURE: the empty state
 * keeps its frames, because an empty airspace is a state the page must also get right.
 *
 * The addresses are real assignments so the vendor column has something true to say, and one of them is locally
 * administered so the frame also carries the answer that is not a vendor at all. */
static size_t cap_ssid(uint8_t *b, size_t at, const char *ssid)
{
    const size_t l = strlen(ssid);
    b[at++] = 0;
    b[at++] = (uint8_t)l;
    memcpy(b + at, ssid, l);
    return at + l;
}

/* A beacon: management, subtype 8. Address 1 broadcast, 2 and 3 the BSSID, the capability privacy bit at byte 34,
 * then the elements - SSID, optionally the WPS vendor element, optionally a WPA2-PSK RSN. */
static size_t cap_beacon(uint8_t *b, const char *ssid, const uint8_t mac[6], bool privacy, bool wps, bool rsn)
{
    memset(b, 0, 36);
    b[0] = 0x80;
    memset(b + 4, 0xFF, 6);
    memcpy(b + 10, mac, 6);
    memcpy(b + 16, mac, 6);
    if (privacy) b[34] |= 0x10;
    size_t at = cap_ssid(b, 36, ssid);
    if (rsn) {
        static const uint8_t RSN[] = { 48, 18, 0x01, 0x00, 0x00, 0x0F, 0xAC, 0x04, 0x01, 0x00,
                                       0x00, 0x0F, 0xAC, 0x04, 0x01, 0x00, 0x00, 0x0F, 0xAC, 0x02 };
        memcpy(b + at, RSN, sizeof RSN);
        at += sizeof RSN;
    }
    if (wps) {
        static const uint8_t WPS[] = { 221, 8, 0x00, 0x50, 0xF2, 0x04, 0x10, 0x04, 0x00, 0x00 };
        memcpy(b + at, WPS, sizeof WPS);
        at += sizeof WPS;
    }
    return at;
}

/* A deauthentication: management, subtype 12, the reason code at byte 24 - the byte the detector reads. */
static size_t cap_deauth(uint8_t *b, const uint8_t bssid[6], const uint8_t dst[6], uint8_t reason)
{
    memset(b, 0, 26);
    b[0] = 0xC0;
    memcpy(b + 4, dst, 6);
    memcpy(b + 10, bssid, 6);
    memcpy(b + 16, bssid, 6);
    b[24] = reason;
    return 26;
}

/* One scenario per page, named by HB_CAPTURE, because the four pages ask four different questions and a single blob
 * answers all of them at once: the first version delivered the storm's forty made-up addresses to every page, and the
 * neighbour page counted them as access points - its band read "16 access points" about a capture that named seven.
 * A page's evidence is the scenario it is about. */
static void cap_deliver(const char *what, void (*cb)(const uint8_t *, int, int8_t, uint8_t))
{
    static const uint8_t hpe[6]    = { 0x00, 0x0B, 0x86, 0x11, 0x22, 0x01 };
    static const uint8_t netgear[6]= { 0x00, 0x09, 0x5B, 0x11, 0x22, 0x02 };
    static const uint8_t tplink[6] = { 0x00, 0x0A, 0xEB, 0x11, 0x22, 0x03 };
    static const uint8_t huawei[6] = { 0x00, 0x18, 0x82, 0x11, 0x22, 0x04 };
    static const uint8_t twin_a[6] = { 0x00, 0x0B, 0x86, 0x33, 0x44, 0x05 };
    static const uint8_t twin_b[6] = { 0x00, 0x0A, 0xEB, 0x33, 0x44, 0x06 };
    static const uint8_t local[6]  = { 0x02, 0x11, 0x22, 0x33, 0x44, 0x55 };
    static const uint8_t bcast[6]  = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
    uint8_t f[128];

    /* The neighbourhood, and the only scenario that has one: a WPA2 network, an open one whose name is on the tripwire
     * list, a WEP one, one that advertises WPS, a twin pair and a locally administered address. Seven addresses. */
    const bool neighbourhood = !what || !strcmp(what, "neighbour") || !strcmp(what, "rogueap") ||
                               !strcmp(what, "deauth");
    if (neighbourhood) {
        cb(f, (int)cap_beacon(f, "lab-net", hpe, true, false, true), -48, 6);
        cb(f, (int)cap_beacon(f, "Free Public WiFi", netgear, false, false, false), -61, 6);
        cb(f, (int)cap_beacon(f, "wep-net", tplink, true, false, false), -72, 6);
        cb(f, (int)cap_beacon(f, "wps-net", huawei, true, true, true), -66, 6);
        cb(f, (int)cap_beacon(f, "home", twin_a, true, false, true), -52, 6);
        cb(f, (int)cap_beacon(f, "home", twin_b, true, false, true), -78, 6);
        cb(f, (int)cap_beacon(f, "phone-hotspot", local, false, false, false), -70, 6);
    }

    /* A7: the surveillance case. Three addresses from the registry's assignments to camera makers, one Tuya module and
     * one camera's default network name, delivered through the app's own callback so the page draws from the detector's
     * inventory. The addresses are the prefixes hb_surv.c carries; the Tuya one is Medium there and the page must draw it
     * as such. */
    if (what && !strcmp(what, "surv")) {
        static const uint8_t hik[6]   = { 0x0C, 0x75, 0xD2, 0x11, 0x22, 0x01 };
        static const uint8_t dahua[6] = { 0x74, 0xC9, 0x29, 0x11, 0x22, 0x02 };
        static const uint8_t tuya[6]  = { 0x1C, 0x90, 0xFF, 0x11, 0x22, 0x03 };
        static const uint8_t plain[6] = { 0x00, 0x0A, 0xEB, 0x11, 0x22, 0x04 };
        static const uint8_t named[6] = { 0x00, 0x09, 0x5B, 0x11, 0x22, 0x05 };
        for (int i = 0; i < 4; i++) cb(f, (int)cap_beacon(f, "IPC-192-168-1-64", hik, true, false, true), -55, 6);
        for (int i = 0; i < 4; i++) cb(f, (int)cap_beacon(f, "IPC-10-0-0-12", dahua, true, false, true), -68, 6);
        for (int i = 0; i < 3; i++) cb(f, (int)cap_beacon(f, "tuya-plug-4a", tuya, true, false, true), -74, 6);
        cb(f, (int)cap_beacon(f, "lab-net", plain, true, false, true), -48, 6);
        cb(f, (int)cap_beacon(f, "IPC-cam-3", named, false, false, false), -80, 6);
    }

    /* A7: the watching state - frames heard and none of them a camera signature. Four addresses from the registry's
     * assignments to other makers, and names no camera ships by default, so the page has a measurement to report and
     * nothing in it: the state between the empty frame and the alert, which no other capture here produces. */
    if (what && !strcmp(what, "surv-plain")) {
        static const uint8_t tpl[6]   = { 0x00, 0x0A, 0xEB, 0x11, 0x22, 0x06 };
        static const uint8_t hua[6]   = { 0x00, 0x18, 0x82, 0x11, 0x22, 0x07 };
        static const uint8_t brk[6]   = { 0x00, 0x0B, 0x86, 0x11, 0x22, 0x08 };
        static const uint8_t other[6] = { 0x00, 0x09, 0x5B, 0x11, 0x22, 0x09 };
        for (int i = 0; i < 2; i++) cb(f, (int)cap_beacon(f, "lab-net", tpl, true, false, true), -51, 6);
        for (int i = 0; i < 2; i++) cb(f, (int)cap_beacon(f, "guest-2", hua, true, false, true), -63, 6);
        cb(f, (int)cap_beacon(f, "office-5g", brk, true, false, true), -70, 6);
        cb(f, (int)cap_beacon(f, "printer-2", other, false, false, false), -77, 6);
    }

    /* A8: a drone's Remote ID beacon. The vendor element (221, OUI FA-0B-BC, type 0x0D) carries a message pack: a Basic
     * ID naming the drone, a Location/Vector with its position and altitude, and a System message with the operator's
     * position - the three the page draws a row from. The addresses are the drone's own and the frames are the ones the
     * app's callback would receive from the radio, so the page draws from the decoder rather than from a number a stub
     * returned. "drone-partial" is the same drone with the pack cut off inside its second message, which is the state
     * the survey asks the page to draw rather than drop. */
    if (what && (!strcmp(what, "drone") || !strcmp(what, "drone-partial"))) {
        static const uint8_t drone[6] = { 0x3C, 0x5A, 0xB4, 0x77, 0x88, 0x99 };
        uint8_t b[128];
        memset(b, 0, sizeof b);
        b[0] = 0x80;                                   /* management, beacon */
        memset(b + 4, 0xFF, 6);
        memcpy(b + 10, drone, 6);
        memcpy(b + 16, drone, 6);
        size_t at = 36;
        b[at++] = 0;                                   /* SSID */
        b[at++] = 9;
        memcpy(b + at, "drone-rid", 9);
        at += 9;
        b[at++] = 221;                                 /* vendor specific: Remote ID */
        const size_t len_at = at++;
        b[at++] = 0xFA;
        b[at++] = 0x0B;
        b[at++] = 0xBC;
        b[at++] = 0x0D;
        const size_t pack_at = at;

        /* Basic ID: serial 1596F3A2B7C94D01E5 */
        b[at] = (uint8_t)((0 << 4) | 2);
        b[at + 1] = 1;
        memcpy(b + at + 2, "1596F3A2B7C94D01E5", 18);
        at += 25;
        /* Location/Vector: 51.5000000 N, 0.1200000 W, 300 m geodetic, 120 m above take-off, 12.5 m/s */
        b[at] = (uint8_t)((1 << 4) | 2);
        b[at + 2] = 180;
        b[at + 3] = 50;
        b[at + 4] = (uint8_t)(63 + 4);
        const int32_t lat = 515000000, lon = -1200000;
        for (int k = 0; k < 4; k++) b[at + 5 + k] = (uint8_t)((uint32_t)lat >> (8 * k));
        for (int k = 0; k < 4; k++) b[at + 9 + k] = (uint8_t)((uint32_t)lon >> (8 * k));
        b[at + 15] = (uint8_t)(2600 & 0xFF);
        b[at + 16] = (uint8_t)(2600 >> 8);
        b[at + 17] = (uint8_t)(2400 & 0xFF);
        b[at + 18] = (uint8_t)(2400 >> 8);
        at += 25;
        /* System: the operator's position, with the flag that says the field is one */
        b[at] = (uint8_t)((4 << 4) | 2);
        b[at + 1] = 0x01;
        const int32_t op_lat = 515010000, op_lon = -1201000;
        for (int k = 0; k < 4; k++) b[at + 2 + k] = (uint8_t)((uint32_t)op_lat >> (8 * k));
        for (int k = 0; k < 4; k++) b[at + 6 + k] = (uint8_t)((uint32_t)op_lon >> (8 * k));
        at += 25;

        if (!strcmp(what, "drone-partial")) at = pack_at + 25 + 9;   /* cut off inside the location message */
        b[len_at] = (uint8_t)(at - pack_at + 4);
        cb(b, (int)at, -61, 6);
    }

    /* A deauthentication burst from one address to the broadcast address: the shape a disconnection attack has. */
    if (what && !strcmp(what, "deauth")) {
        for (int i = 0; i < 30; i++) cb(f, (int)cap_deauth(f, twin_a, bcast, 7), -45, 6);
    }

    /* A storm of new addresses, and nothing else: the page counts addresses it has not seen before, so a capture with
     * the neighbourhood in front of it would answer with a smaller number for a reason the page does not say. */
    if (what && !strcmp(what, "storm")) {
        for (int i = 0; i < 40; i++) {
            uint8_t mac[6] = { 0x02, 0x33, 0x44, 0x55, (uint8_t)i, (uint8_t)(0x60 + i) };
            char nm[16];
            snprintf(nm, sizeof nm, "storm-%02d", i);
            cb(f, (int)cap_beacon(f, nm, mac, false, false, false), (int8_t)(-82 - (i % 8)), 6);
        }
    }
}

hb_result_t hb_hal_wifi_promiscuous(const char *owner, bool on,
                                   void (*cb)(const uint8_t *, int, int8_t, uint8_t))
{
    if (!on) { s_channel = 0; return cap_drop(owner); }
    const hb_result_t r = cap_take(owner);
    /* The capture is delivered only once the lease is held, because a frame delivered to an app that was refused the
     * radio is a page about a capture the device could not have made. */
    if (r == HB_OK && cb && getenv("HB_CAPTURE")) cap_deliver(getenv("HB_CAPTURE"), cb);
    return r;
}

hb_result_t hb_hal_wifi_set_channel(const char *owner, uint8_t channel)
{
    if (!owner || !owner[0] || channel < 1) return HB_ERR_ARG;
    if (!hb_region_channel_allowed(hb_region_current(), channel)) return HB_ERR_PERM;
    if (!cap_hold_find(owner)) return HB_ERR_BUSY;
    s_channel = channel;
    return HB_OK;
}

uint8_t hb_hal_wifi_channel(void) { return s_channel; }
/* The IR front end is not a host stub: hb_hal_ir.c is compiled into the render and
 * defines these, because the gate, the lease and the outcome record around a
 * transmit are the same code on both targets and the branch that added them was
 * never compiled here. */
/* N8: the boot self-test's radio step asks the HAL whether the part answers, and a harness that always answers yes can
 * only ever drive the step's pass. HB_NO_RADIO makes the three probes answer the way a board without the parts does,
 * while the board profile still claims them - which is the state the step exists for: a claimed part that does not
 * answer. Unset everywhere else, so no frame changes. */
static bool no_radio(void) { const char *v = getenv("HB_NO_RADIO"); return v && v[0] && strcmp(v, "0") != 0; }
bool hb_hal_nfc_present(void) { return !no_radio(); }
/* The harness's scripted chip. With HB_FAKE_NFC_UID unset the host has no reader path and says
 * so, which is what the device says on a board with no driver. Set, the bytes go through the same
 * codec the device runs, so a frame shows the real conversation - and the tag in it came from an
 * environment variable, which is why every frame taken this way is captioned as harness state. */
static uint8_t s_nfc_rx[64];
static size_t s_nfc_rx_n, s_nfc_stage;

static int fake_nfc_write(void *ctx, const uint8_t *b, size_t n)
{
    (void)ctx; (void)b; (void)n;
    s_nfc_rx_n = 0; s_nfc_stage = 0;
    const char *hex = getenv("HB_FAKE_NFC_UID");
    if (!hex) return -1;
    uint8_t uid[HB_PN532_UID_MAX];
    size_t len = 0;
    for (const char *q = hex; q[0] && q[1] && len < HB_PN532_UID_MAX; q += 2) {
        unsigned v = 0;
        if (sscanf(q, "%2x", &v) != 1) break;
        uid[len++] = (uint8_t)v;
    }
    if (len == 0) return -1;
    /* D5 4B NbTg Tg SENS_RES(2) SEL_RES NFCIDLength NFCID */
    uint8_t body[8 + HB_PN532_UID_MAX];
    size_t bn = 0;
    body[bn++] = 0xD5; body[bn++] = 0x4B; body[bn++] = 0x01; body[bn++] = 0x01;
    body[bn++] = 0x00; body[bn++] = 0x04; body[bn++] = 0x08; body[bn++] = (uint8_t)len;
    memcpy(body + bn, uid, len); bn += len;
    s_nfc_rx_n = hb_pn532_frame(s_nfc_rx, sizeof(s_nfc_rx), body, bn);
    return s_nfc_rx_n ? 0 : -1;
}

static int fake_nfc_read(void *ctx, uint8_t *b, size_t n, size_t *got, int timeout_ms)
{
    (void)ctx; (void)timeout_ms; *got = 0;
    static const uint8_t ACK[6] = { 0x00, 0x00, 0xFF, 0x00, 0xFF, 0x00 };
    if (s_nfc_stage == 0) { memcpy(b, ACK, 6); *got = 6; s_nfc_stage = 1; return 0; }
    if (s_nfc_stage == 1 && s_nfc_rx_n && n >= s_nfc_rx_n) {
        memcpy(b, s_nfc_rx, s_nfc_rx_n); *got = s_nfc_rx_n; s_nfc_stage = 2;
    }
    return 0;
}

hb_result_t hb_hal_nfc_poll(char *u, size_t n)
{
    if (u && n) u[0] = 0;
    if (getenv("HB_FAKE_NFC_UID") == NULL) return HB_ERR_NOT_IMPL;
    hb_pn532_bus_t bus = { fake_nfc_write, fake_nfc_read, NULL };
    uint8_t uid[HB_PN532_UID_MAX];
    size_t len = 0;
    const hb_pn532_outcome_t o = hb_pn532_read_uid(&bus, uid, sizeof(uid), &len, 200);
    if (o == HB_PN532_NO_TAG) return HB_ERR_NO_TAG;
    if (o != HB_PN532_TAG) return HB_ERR_READER;
    if (hb_pn532_uid_hex(uid, len, u, n) == 0) return HB_ERR_ARG;
    return HB_OK;
}
bool hb_hal_subghz_present(void) { return !no_radio(); }
hb_result_t hb_hal_subghz_status(char *o, size_t n) { snprintf(o, n, "CC1101 answers on SPI, no receive path yet"); return HB_OK; }
size_t hb_hal_sensor_count(void) { return 2; }
const char *hb_hal_sensor_chip(size_t i) { return i == 0 ? "SHT3x" : "unclaimed"; }
bool hb_hal_sensor_has_driver(size_t i) { return i == 0; }
hb_result_t hb_hal_sensor_read(size_t i, char *l, size_t ln, float *v, char *u, size_t un)
{
    if (i == 0) { snprintf(l, ln, "Temperature"); snprintf(u, un, "C"); *v = 31.4f; return HB_OK; }
    if (i == 1) { snprintf(l, ln, "Humidity"); snprintf(u, un, "%%"); *v = 46.0f; return HB_OK; }
    return HB_ERR_ARG;
}
/* Q455: the state the harness could not draw. hb_hal_storage_mounted() answered true unconditionally, so no
 * frame in the sweep was ever a frame of a device whose storage never mounted: the boot band could be forced to
 * FAIL by the fixture, but every page after it - the strip's FAT tag, the launcher's tile - still drew storage the
 * tree had not mounted, and the claim "the session that follows does not draw a card it does not have" had nothing
 * on the glass to test it. HB_NO_STORAGE makes the mount fail and the answer false for the whole session. A device
 * never compiles this file, and the default is the state a healthy device is in. */
static bool host_no_storage(void)
{
    const char *v = getenv("HB_NO_STORAGE");
    return v && v[0] && strcmp(v, "0") != 0;
}
hb_result_t hb_hal_storage_mount(void) { return host_no_storage() ? HB_ERR_NO_HW : HB_OK; }
/* Q299 closed/Q302 closed: the host answered "mounted" always, so the one storage state with a long name - the one a 170 px
 * column has to lay out - could not be rendered at all. The knob names the state, and the default is the state
 * a healthy device is in. */
hb_storage_state_t hb_hal_storage_state(void)
{
    const char *v = getenv("HB_STORAGE_STATE");
    if (v && !strcmp(v, "formatted")) return HB_STORAGE_FORMATTED;
    if (v && !strcmp(v, "damaged")) return HB_STORAGE_DAMAGED;
    if (v && !strcmp(v, "absent")) return HB_STORAGE_ABSENT;
    return HB_STORAGE_MOUNTED;
}
const char *hb_storage_state_name(hb_storage_state_t st) { switch (st) { case HB_STORAGE_MOUNTED: return "mounted"; case HB_STORAGE_FORMATTED: return "formatted (was blank)"; case HB_STORAGE_DAMAGED: return "damaged, not formatted"; default: return "unavailable"; } }
bool hb_hal_storage_mounted(void) { return !host_no_storage(); }
/* Q708: a card with no room is a device state, not a hypothetical. HB_STORAGE_FULL=1 makes the host volume report
 * itself full (a hundred kilobytes left, under the log's floor) so a scene can draw the pages that say so. */
hb_result_t hb_hal_storage_usage(uint32_t *u, uint32_t *t)
{
    const char *full = getenv("HB_STORAGE_FULL");
    const bool no_room = full != NULL && full[0] != 0 && strcmp(full, "0") != 0;
    if (u) *u = no_room ? 3899900 : 1300000;
    if (t) *t = 3900000;
    return HB_OK;
}
/* The scene fixture needs a directory it can fill, and a host run must not write to /storage: a path in
 * the environment keeps the default true (nothing mounted, the page says so) while letting a frame show a
 * real listing. */
const char *hb_hal_storage_root(void)
{
    /* Q22 closed: the same state the test stub can enter - a card that is present and refuses a write. A
     * character device as the parent makes mkdir and fopen fail with ENOTDIR while mounted() and the
     * size still answer as a healthy card, which is the only state that reaches the writer's own error
     * paths. A device never compiles this file. */
    const char *fail = getenv("HB_STORAGE_FAIL");
    if (fail && !strcmp(fail, "write")) { return "/dev/null/hb-card-unwritable"; }
    const char *r = getenv("HB_STORAGE_ROOT");
    /* Q708: the host default was "/storage", the device path. Nothing can create it as an unprivileged process, so every
     * open under it failed - hb_log wrote <root>/logs/system.log, could not make <root>, took the WARN line "the log file
     * could not be opened", and the harness refused the frame for logging. The pages whose whole subject is a refusal drew
     * nothing, and three gates read that as page failures. The host root is now a directory this file makes and returns,
     * which is the one place that answers where the card is: hb_log, hb_trust's case captures and hb_console's inbox all
     * call this function and none of them build a path of their own. HB_STORAGE_ROOT still overrides it, and
     * HB_STORAGE_FAIL=write still returns a root inside /dev/null so the refusal stays for a card that genuinely refuses. */
    static const char *host_root = "/tmp/hb-host-card";
    const char *root = (r && r[0]) ? r : host_root;
    if (strcmp(root, host_root) == 0) mkdir(host_root, 0777);
    return root;
}
bool hb_hal_storage_alias(const char *dir, const char *name, char *out, size_t n)
{
    /* No volume here keeps a short name, so this builds the one the driver would: every character it cannot
     * put in the 8.3 field becomes an underscore, the tail becomes ~1, the extension is three upper-case
     * characters. It is the same rule ff.c applies when it generates the alias (the character becomes '_' when
     * the codepage cannot map it), which is why the frame can show the row a card would - and it is the
     * harness's answer, not a card's: the alias on a real card is the driver's. */
    (void)dir;
    if (!name || !out || n < 13) return false;
    const char *dot = strrchr(name, '.');
    const size_t stem = (dot && dot != name) ? (size_t)(dot - name) : strlen(name);
    char a[16];   /* 8 + "~1" + "." + 3 + NUL */
    size_t k = 0;
    for (size_t i = 0; i < stem && k < 8; i++) {
        const unsigned char c = (unsigned char)name[i];
        a[k++] = (c >= 0x20 && c < 0x7F && !strchr("+,;=[]", (int)c))
                     ? (char)((c >= 'a' && c <= 'z') ? c - 32 : c)
                     : '_';
    }
    a[k++] = '~';
    a[k++] = '1';
    if (dot && dot != name) {
        a[k++] = '.';
        for (size_t i = 0; i < 3; i++) {
            const unsigned char c = (unsigned char)dot[1 + i];
            if (!c) break;
            a[k++] = (c >= 0x20 && c < 0x7F) ? (char)((c >= 'a' && c <= 'z') ? c - 32 : c) : '_';
        }
    }
    a[k] = 0;
    snprintf(out, n, "%s", a);
    return true;
}

hb_result_t hb_hal_power_battery(int *p, bool *c) { if (p) *p = 78; if (c) *c = false; return HB_OK; }
hb_result_t hb_hal_power_temp(float *c) { if (c) *c = 41.5f; return HB_OK; }
// ---- CSI (no radio in the host build) ---------------------------------------
hb_result_t hb_hal_wifi_csi(const char *owner, bool on,
                            void (*cb)(const int8_t *buf, uint16_t len, int8_t rssi))
{
    (void)cb;
    // No radio on a desktop, but the ownership rules are the device's: the capture
    // arbiter is real, so a second feature asking for capture is refused here too.
    /* A15: a filter that will not close. The device's esp_wifi wrapper can refuse the stop, and the app's stop path
     * assumed it never would - it dropped the capture bit and told the page STOPPED regardless. Off unless asked. */
    if (!on && getenv("HB_CSI_STOP_FAIL") && strcmp(getenv("HB_CSI_STOP_FAIL"), "0") != 0) return HB_ERR;
    return on ? cap_take(owner) : cap_drop(owner);
}
uint32_t hb_hal_wifi_csi_count(void) { return 0; }

// No PSRAM on a desktop: the render harness says so rather than pretending.
bool hb_hal_board_psram_present(void) { return false; }
uint32_t hb_hal_board_psram_total_kb(void) { return 0; }
#else
int hb_hal_host_unused(void) { return 0; }
#endif

/* The running image, for the host: the file named by HB_IMAGE_BIN, hashed with the same SHA-256 the device uses. A harness
 * that can name an image can present a provisioned board, which is the state the boot check is about; a harness that
 * cannot answers false and the eval answers UNVERIFIABLE, which is also true.
 *
 * Host only, and that is a build fact rather than a comment: the device reads its own partition in hb_hal_image.c and
 * has no fopen, no getenv and no malloc to spare. This block sat outside the file's HB_HOST_BUILD guard and broke the
 * device build - "implicit declaration of function 'getenv'" at the first line of it - while every host build and every
 * suite stayed green, because nothing in the host set compiles this file without HB_HOST_BUILD. */
#ifdef HB_HOST_BUILD
#include "hb_hal_image.h"
#include "hb_crypto.h"
#include <stdio.h>
#include <stdlib.h>
/* A3: the fixture file is the host's partition, and the manifest's image_size is the window into it. A real partition
 * is larger than the image it holds, so the fixture must be able to be as well - a file that is exactly the image can
 * never tell a digest of the image from a digest of the partition, which is why the defect this covers was invisible
 * on the host. */
static uint32_t host_image_length(const char *path, FILE **out)
{
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return 0; }
    const long n = ftell(f);
    if (n <= 0) { fclose(f); return 0; }
    rewind(f);
    *out = f;
    return (uint32_t)n;
}

uint32_t hb_hal_image_capacity(void)
{
    const char *path = getenv("HB_IMAGE_BIN");
    if (!path || !path[0]) return 0;
    FILE *f = NULL;
    const uint32_t n = host_image_length(path, &f);
    if (f) fclose(f);
    return n;
}

bool hb_hal_image_digest(uint32_t image_size, uint8_t out[32])
{
    const char *path = getenv("HB_IMAGE_BIN");
    /* The trace exists because a verdict that is identical for three different inputs is not choosing wrongly, it is not
     * receiving the input: print what the environment gave, what was read, and what came back, so "the value never
     * arrived" can be told from "the value arrived and was judged". Host builds only, off unless asked. */
    const bool trace = getenv("HB_IMAGE_TRACE") != NULL;
    if (trace) {
        fprintf(stderr, "image|HB_IMAGE_BIN=%s|out=%s|window=%u\n", path ? path : "(unset)", out ? "yes" : "no",
                (unsigned)image_size);
    }
    if (!path || !path[0] || !out) return false;
    FILE *f = NULL;
    const uint32_t n = host_image_length(path, &f);
    if (!f) return false;
    if (image_size == 0 || image_size > n) {
        if (trace) fprintf(stderr, "image|window %u does not fit the %u byte(s) the fixture holds\n",
                           (unsigned)image_size, (unsigned)n);
        fclose(f);
        return false;
    }
    /* The window is small enough to hold for a hash and the host has the memory for it; the device reads its partition in
     * chunks instead (hb_hal_image.c), because there the image is the running one and there is no heap to spare. */
    uint8_t *buf = malloc(image_size);
    if (!buf) { fclose(f); return false; }
    const size_t got = fread(buf, 1, image_size, f);
    bool ok = (got == image_size) && !ferror(f);
    fclose(f);
    if (ok) ok = hb_sha256(buf, got, out) == HB_OK;
    if (trace) {
        fprintf(stderr, "image|read %zu byte(s)|sha=%s|ok=%d\n", got, ok ? "computed" : "failed", ok ? 1 : 0);
        if (ok) {
            fprintf(stderr, "image|digest=");
            for (int i = 0; i < 32; i++) fprintf(stderr, "%02x", out[i]);
            fprintf(stderr, "\n");
        }
    }
    free(buf);
    return ok;
}

#else
/* The device's digest is hb_hal_image.c's, over its own partition. A device binary that asks this file for one is a
 * link error rather than a false answer, which is the louder of the two. */
#endif
