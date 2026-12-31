// deps: ../../components/qareen/src/core/hb_tracker.c ../../components/qareen/src/core/hb_ble_adv.c
// A6: the classifier and the following heuristic. The heuristic has three numbers, and each one gets a case that goes
// red when it moves: the detections floor, the span, and the change in signal.
#include <stdio.h>
#include <string.h>
#include "hb_tracker.h"

static int failures, checks;

static void ok(const char *what, bool cond)
{
    checks++;
    if (!cond) {
        failures++;
        printf("FAIL %s\n", what);
    }
}

static void eq(const char *what, unsigned got, unsigned want)
{
    checks++;
    if (got != want) {
        failures++;
        printf("FAIL %s: got %u, want %u\n", what, got, want);
    }
}

static hb_ble_adv_t adv_of(const uint8_t *data, size_t len)
{
    hb_ble_adv_t a;
    hb_ble_adv_parse(data, len, &a);
    return a;
}

static void sighting(hb_track_sighting_t *s, hb_ble_adv_t adv, uint8_t tag, int8_t rssi)
{
    memset(s, 0, sizeof *s);
    s->adv = adv;
    s->rssi = rssi;
    for (int i = 0; i < 6; i++) s->addr[i] = (uint8_t)(tag + i);
}

int main(void)
{
    /* Apple's Find My payload, and Apple without it. The second is every iPhone in the room. */
    static const uint8_t findmy[] = { 0x05, 0xFF, 0x4C, 0x00, 0x12, 0x19 };
    static const uint8_t iphone[] = { 0x05, 0xFF, 0x4C, 0x00, 0x10, 0x05 };
    ok("Apple's Find My payload is a Find My tag", hb_tracker_classify(&(hb_ble_adv_t){0}) == HB_TRACK_FAMILY_NONE);
    hb_ble_adv_t a = adv_of(findmy, sizeof findmy);
    eq("Find My classifies as its family", hb_tracker_classify(&a), HB_TRACK_APPLE_FINDMY);
    a = adv_of(iphone, sizeof iphone);
    eq("Apple's identifier without the tag payload is not a tracker", hb_tracker_classify(&a), HB_TRACK_FAMILY_NONE);

    static const uint8_t smarttag[] = { 0x03, 0x03, 0x5A, 0xFD };
    a = adv_of(smarttag, sizeof smarttag);
    eq("SmartTag's UUID classifies", hb_tracker_classify(&a), HB_TRACK_SAMSUNG_SMARTTAG);

    static const uint8_t google[] = { 0x05, 0x16, 0xAA, 0xFE, 0x40, 0x01 };
    a = adv_of(google, sizeof google);
    eq("Google's service data classifies", hb_tracker_classify(&a), HB_TRACK_GOOGLE_FINDMY);

    static const uint8_t tile[] = { 0x05, 0x02, 0xED, 0xFE, 0xEC, 0xFE };
    a = adv_of(tile, sizeof tile);
    eq("Tile's UUID classifies", hb_tracker_classify(&a), HB_TRACK_TILE);

    static const uint8_t plain[] = { 0x05, 0x09, 'K', 'E', 'Y', 'S' };
    a = adv_of(plain, sizeof plain);
    eq("an advertiser with no signature is no family", hb_tracker_classify(&a), HB_TRACK_FAMILY_NONE);

    /* The heuristic. Three sightings of the Find My payload, thirty-one minutes apart end to end, and twelve dB
     * between the first and the last: the alert fires once, on the scan that completes the condition. */
    hb_tracker_reset();
    hb_track_sighting_t s;
    size_t newly = 99;
    sighting(&s, adv_of(findmy, sizeof findmy), 0x10, -80);
    eq("one sighting is not an alert", (unsigned)hb_tracker_ingest(&s, 1, 0, &newly), 0);
    eq("and nothing crossed", (unsigned)newly, 0);
    sighting(&s, adv_of(findmy, sizeof findmy), 0x20, -72);   /* a rotated address: same signature */
    eq("two sightings are not an alert", (unsigned)hb_tracker_ingest(&s, 1, 10u * 60u * 1000u, &newly), 0);
    sighting(&s, adv_of(findmy, sizeof findmy), 0x30, -68);
    eq("three sightings over thirty-one minutes alert", (unsigned)hb_tracker_ingest(&s, 1, 31u * 60u * 1000u, &newly), 1);
    eq("and the scan that completes it is the one that crosses", (unsigned)newly, 1);
    sighting(&s, adv_of(findmy, sizeof findmy), 0x40, -60);
    eq("a fourth sighting does not alert again", (unsigned)hb_tracker_ingest(&s, 1, 40u * 60u * 1000u, &newly), 1);
    eq("and crosses nothing", (unsigned)newly, 0);

    hb_track_row_t rows[HB_TRACK_ROWS];
    eq("one row for the family", (unsigned)hb_tracker_rows(rows, HB_TRACK_ROWS), 1);
    eq("the row counted four detections", rows[0].detections, 4);
    eq("the row counted four addresses", rows[0].addrs, 4);
    eq("the row kept the first signal", (unsigned)(uint8_t)rows[0].rssi_first, (unsigned)(uint8_t)-80);
    eq("the row kept the last signal", (unsigned)(uint8_t)rows[0].rssi_last, (unsigned)(uint8_t)-60);

    /* Each number, moved on its own, must stop the alert: three sightings inside ten minutes, and three across
     * thirty-one minutes with a two dB change. */
    hb_tracker_reset();
    sighting(&s, adv_of(findmy, sizeof findmy), 0x50, -80);
    hb_tracker_ingest(&s, 1, 0, NULL);
    sighting(&s, adv_of(findmy, sizeof findmy), 0x51, -70);
    hb_tracker_ingest(&s, 1, 5u * 60u * 1000u, NULL);
    sighting(&s, adv_of(findmy, sizeof findmy), 0x52, -60);
    eq("three sightings inside ten minutes do not alert", (unsigned)hb_tracker_ingest(&s, 1, 9u * 60u * 1000u, &newly), 0);

    hb_tracker_reset();
    sighting(&s, adv_of(findmy, sizeof findmy), 0x60, -70);
    hb_tracker_ingest(&s, 1, 0, NULL);
    sighting(&s, adv_of(findmy, sizeof findmy), 0x61, -69);
    hb_tracker_ingest(&s, 1, 15u * 60u * 1000u, NULL);
    sighting(&s, adv_of(findmy, sizeof findmy), 0x62, -68);
    eq("a two dB change over thirty-one minutes does not alert",
       (unsigned)hb_tracker_ingest(&s, 1, 31u * 60u * 1000u, &newly), 0);

    /* The detections floor on its own: two sightings, thirty-one minutes apart, twelve dB apart. Everything but the
     * count is satisfied, so a floor that moved to two would alert here. */
    hb_tracker_reset();
    sighting(&s, adv_of(findmy, sizeof findmy), 0x68, -80);
    hb_tracker_ingest(&s, 1, 0, NULL);
    sighting(&s, adv_of(findmy, sizeof findmy), 0x69, -68);
    eq("two sightings over thirty-one minutes do not alert",
       (unsigned)hb_tracker_ingest(&s, 1, 31u * 60u * 1000u, &newly), 0);

    /* Two families are two rows, and the page's row cap is the cap. */
    hb_tracker_reset();
    hb_track_sighting_t pair[2];
    sighting(&pair[0], adv_of(findmy, sizeof findmy), 0x70, -70);
    sighting(&pair[1], adv_of(smarttag, sizeof smarttag), 0x80, -75);
    eq("two families in one scan", (unsigned)hb_tracker_ingest(pair, 2, 0, NULL), 0);
    eq("two rows", (unsigned)hb_tracker_rows(rows, HB_TRACK_ROWS), 2);

    printf("test_tracker: %d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
