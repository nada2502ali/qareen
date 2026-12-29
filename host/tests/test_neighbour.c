// deps: ../../components/qareen/src/core/hb_detect.c ../../components/qareen/src/core/hb_rsn.c ../../components/qareen/src/core/hb_oui.c ../tests/stub_log.c
// A4 NEIGHBOURHOOD: the inventory, measured on the table rather than on a page.
//
// Five sentences, each able to fail alone:
//   1. one sample's signal is that sample - an average of one is not a moving number
//   2. a run of samples moves the average towards them, and never past them
//   3. WPS is "advertised" when the beacon carries the element, and the absence of the element is not "off"
//   4. the channel counter reports frames per second over the time it actually measured
//   5. the inventory is ordered by channel, then by signal, and it says how many APs it could not hold
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include "hb_detect.h"
#include "hb_oui.h"

static int s_pass, s_fail;
static void check(const char *what, bool ok)
{
    if (ok) s_pass++;
    else { s_fail++; printf("  FAIL %s\n", what); }
}

static void beacon(hb_frame_t *f, const char *ssid, const uint8_t bssid[6], uint16_t chan,
                   int8_t rssi, uint32_t ts, bool wps)
{
    memset(f, 0, sizeof(*f));
    f->type = HB_FR_BEACON;
    f->sec = HB_SEC_WPA2;
    f->chan = chan;
    f->rssi = rssi;
    f->ts_ms = ts;
    f->wps = wps;
    snprintf(f->ssid, sizeof f->ssid, "%s", ssid);
    f->ssid_len = (uint8_t)strlen(ssid);
    memcpy(f->bssid, bssid, 6);
    memcpy(f->src, bssid, 6);
}

int main(void)
{
    hb_frame_t f;
    hb_finding_t out[8];
    hb_ap_t aps[8];
    uint8_t mac[6] = { 0x10, 0x20, 0x30, 0x40, 0x50, 0x01 };

    /* 1. One sample. */
    hb_detect_reset();
    beacon(&f, "home", mac, 6, -60, 1000, false);
    hb_detect_feed(&f, out, 8);
    size_t n = hb_detect_aps(aps, 8);
    check("an AP is in the inventory after one beacon", n == 1);
    check("one sample's signal is that sample", n == 1 && aps[0].rssi == -60);

    /* 2. A run of samples moves the average towards them and never past them. */
    for (int i = 0; i < 7; i++) {
        beacon(&f, "home", mac, 6, -40, 1100u + (uint32_t)i * 100u, false);
        hb_detect_feed(&f, out, 8);
    }
    n = hb_detect_aps(aps, 8);
    check("the average moves towards the new samples", n == 1 && aps[0].rssi > -60 && aps[0].rssi < -40);
    check("the average never passes the samples it averages", n == 1 && aps[0].rssi <= -40);

    /* 3. WPS advertised, and not advertised. Two addresses, so both answers are in one inventory. */
    uint8_t mac2[6] = { 0x10, 0x20, 0x30, 0x40, 0x50, 0x02 };
    hb_detect_reset();
    beacon(&f, "withwps", mac, 1, -50, 1000, true);
    hb_detect_feed(&f, out, 8);
    beacon(&f, "nowps", mac2, 1, -70, 1100, false);
    hb_detect_feed(&f, out, 8);
    n = hb_detect_aps(aps, 8);
    bool saw_wps = false, saw_no = false;
    for (size_t i = 0; i < n; i++) {
        if (aps[i].wps) saw_wps = true;
        else saw_no = true;
    }
    check("WPS advertised is in the inventory", saw_wps);
    check("no WPS element reads as not advertised, not as off", saw_no);

    /* 4. Frames per second over the time measured. */
    hb_detect_reset();
    for (int i = 0; i < 10; i++) {
        beacon(&f, "load", mac, 6, -50, 1000u + (uint32_t)i * 100u, false);
        hb_detect_feed(&f, out, 8);
    }
    uint32_t fps = 0, elapsed = 0;
    hb_detect_chan_load(6, &fps, &elapsed);
    check("the channel load is frames per second", fps >= 9 && fps <= 11);
    check("the load says how long it measured", elapsed > 0);

    /* 5. Order: channel first, then the stronger signal. */
    hb_detect_reset();
    uint8_t m3[6] = { 0x10, 0x20, 0x30, 0x40, 0x50, 0x03 };
    uint8_t m4[6] = { 0x10, 0x20, 0x30, 0x40, 0x50, 0x04 };
    beacon(&f, "six", m3, 6, -80, 1000, false);
    hb_detect_feed(&f, out, 8);
    beacon(&f, "one-weak", mac, 1, -80, 1100, false);
    hb_detect_feed(&f, out, 8);
    beacon(&f, "one-strong", m4, 1, -40, 1200, false);
    hb_detect_feed(&f, out, 8);
    n = hb_detect_aps(aps, 8);
    check("the inventory is ordered by channel then signal",
          n == 3 && aps[0].chan == 1 && aps[1].chan == 1 && aps[2].chan == 6 &&
          aps[0].rssi >= aps[1].rssi);

    /* 6. The WPS element is read from the frame, not set by the caller: a raw beacon carrying vendor IE 221 with OUI
     * 00-50-F2 and type 04 is an AP that advertises WPS, and the same beacon without it is one that does not. */
    {
        uint8_t raw[128];
        uint8_t m5[6] = { 0x10, 0x20, 0x30, 0x40, 0x50, 0x05 };
        hb_detect_reset();
        memset(raw, 0, sizeof raw);
        raw[0] = 0x80;
        memset(&raw[4], 0xFF, 6);
        memcpy(&raw[10], m5, 6);
        memcpy(&raw[16], m5, 6);
        size_t at = 36;
        const char *nm = "raw";
        raw[at++] = 0; raw[at++] = 3; memcpy(&raw[at], nm, 3); at += 3;
        /* WPS: 221, len 8, OUI 00 50 F2, type 04, version 10 04, then a zero-length terminator pair */
        raw[at++] = 221; raw[at++] = 8;
        raw[at++] = 0x00; raw[at++] = 0x50; raw[at++] = 0xF2; raw[at++] = 0x04;
        raw[at++] = 0x10; raw[at++] = 0x04; raw[at++] = 0x00; raw[at++] = 0x00;
        hb_detect_feed_raw(raw, at, -50, 6, 1000, out, 8);
        n = hb_detect_aps(aps, 8);
        check("the WPS element is read from the frame", n == 1 && aps[0].wps);

        hb_detect_reset();
        at = 36;
        raw[at++] = 0; raw[at++] = 3; memcpy(&raw[at], nm, 3); at += 3;
        hb_detect_feed_raw(raw, at, -50, 6, 1000, out, 8);
        n = hb_detect_aps(aps, 8);
        check("a beacon without the element is not advertised, not off", n == 1 && !aps[0].wps);
    }

    /* 7. The vendor column: a prefix the table holds reads its vendor, one it does not reads nothing, and the count is
     * the table's own number rather than a word the page keeps beside it. */
    {
        uint8_t known[6]   = { 0x00, 0x0B, 0x86, 0x11, 0x22, 0x33 };
        uint8_t known2[6]  = { 0x00, 0x09, 0x5B, 0x11, 0x22, 0x33 };
        uint8_t unknown[6] = { 0xDE, 0xAD, 0xBE, 0x11, 0x22, 0x33 };
        const char *v1 = hb_oui_vendor(known);
        const char *v2 = hb_oui_vendor(known2);
        check("a prefix the table holds reads its vendor", v1 != NULL && strcmp(v1, "HPE/Aruba") == 0);
        check("two prefixes the table holds read two different vendors", v2 != NULL && strcmp(v2, "NETGEAR") == 0);
        check("a prefix the table does not hold reads nothing, not a guess", hb_oui_vendor(unknown) == NULL);
        check("the count is the number of prefixes the table holds", hb_oui_count() == 48);
    }

    /* 8. A locally administered address is nobody's vendor even when its first three bytes are in the table: a
     * randomiser or a virtual interface makes that address up, and naming the vendor it copies is the page inventing a
     * fact about who is transmitting. */
    {
        uint8_t local[6]  = { 0x02, 0x0B, 0x86, 0x11, 0x22, 0x33 };
        uint8_t global[6] = { 0x00, 0x0B, 0x86, 0x11, 0x22, 0x33 };
        check("a locally administered address is not given a vendor", hb_oui_vendor(local) == NULL);
        check("the same three bytes without the local bit do read a vendor", hb_oui_vendor(global) != NULL);
    }

    printf("test_neighbour: %d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
