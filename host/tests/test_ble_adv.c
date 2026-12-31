// deps: ../../components/qareen/src/core/hb_ble_adv.c
// A6: the advertisement parser. Every case is a byte string a device in radio range can send, and the hostile ones
// are the point: an advertisement is written by whoever is nearby, so a length octet is a claim and not a fact.
#include <stdio.h>
#include <string.h>
#include "hb_ble_adv.h"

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

int main(void)
{
    hb_ble_adv_t a;

    /* A name and nothing else: the shape the old parser handled, which must keep working. */
    static const uint8_t named[] = { 0x05, 0x09, 'K', 'E', 'Y', 'S' };
    hb_ble_adv_parse(named, sizeof named, &a);
    ok("a complete local name is read", strcmp(a.name, "KEYS") == 0);
    ok("no manufacturer data means no company", !a.has_company);
    eq("no service UUIDs declared", a.n_services, 0);

    /* Apple's Find My: company 0x004C, type 0x12, then the payload. This is the row A6 exists for. */
    static const uint8_t findmy[] = { 0x05, 0xFF, 0x4C, 0x00, 0x12, 0x19 };
    hb_ble_adv_parse(findmy, sizeof findmy, &a);
    ok("Apple's company identifier is read little-endian", a.has_company && a.company_id == 0x004C);
    eq("Apple's type octet is read", a.apple_type, 0x12);

    /* Samsung SmartTag: the 16-bit service UUID 0xFD5A. */
    static const uint8_t smarttag[] = { 0x03, 0x03, 0x5A, 0xFD };
    hb_ble_adv_parse(smarttag, sizeof smarttag, &a);
    eq("a declared service UUID is read", a.n_services, 1);
    eq("SmartTag's UUID", a.n_services ? a.services[0] : 0, 0xFD5A);

    /* Google Find My Device: service data for 0xFEAA rather than a declared UUID. */
    static const uint8_t google[] = { 0x05, 0x16, 0xAA, 0xFE, 0x40, 0x01 };
    hb_ble_adv_parse(google, sizeof google, &a);
    eq("a service-data UUID is read", a.n_services, 1);
    eq("Google's UUID from service data", a.n_services ? a.services[0] : 0, 0xFEAA);

    /* Tile: two partial UUIDs in one element. */
    static const uint8_t tile[] = { 0x05, 0x02, 0xED, 0xFE, 0xEC, 0xFE };
    hb_ble_adv_parse(tile, sizeof tile, &a);
    eq("both Tile UUIDs are read", a.n_services, 2);
    eq("Tile's first UUID", a.n_services > 0 ? a.services[0] : 0, 0xFEED);
    eq("Tile's second UUID", a.n_services > 1 ? a.services[1] : 0, 0xFEEC);

    /* Hostile: one element claims 200 bytes inside a 6-byte advertisement. The walk must stop, and nothing may be
     * read past the end - the defect Q08 recorded, which this parser inherits the duty to keep closed. */
    static const uint8_t overlong[] = { 0xC8, 0x09, 'A', 'B', 'C', 'D' };
    hb_ble_adv_parse(overlong, sizeof overlong, &a);
    ok("an element that runs past the end is not read", a.name[0] == 0);

    /* A zero length ends the advertisement: the bytes after it are padding, not a second element. */
    static const uint8_t padded[] = { 0x00, 0x03, 0x03, 0x5A, 0xFD };
    hb_ble_adv_parse(padded, sizeof padded, &a);
    eq("a zero-length element ends the walk", a.n_services, 0);

    /* More services than the table holds: capped, not overflowed. */
    static const uint8_t many[] = { 0x0B, 0x03, 0x01, 0x00, 0x02, 0x00, 0x03, 0x00, 0x04, 0x00, 0x05, 0x00 };
    hb_ble_adv_parse(many, sizeof many, &a);
    eq("services are capped at the table's bound", a.n_services, HB_BLE_ADV_SERVICES);

    /* A truncated element: two bytes of a three-byte element. */
    static const uint8_t cut[] = { 0x03, 0x03, 0x5A };
    hb_ble_adv_parse(cut, sizeof cut, &a);
    eq("a truncated element is not read", a.n_services, 0);

    /* Nothing at all. */
    hb_ble_adv_parse(NULL, 0, &a);
    ok("an empty advertisement clears the result", a.name[0] == 0 && !a.has_company && a.n_services == 0);

    /* A second manufacturer element does not overwrite the first: the identity a row was classified on cannot be
     * changed by a later element in the same advertisement. */
    static const uint8_t twice[] = { 0x03, 0xFF, 0x4C, 0x00, 0x03, 0xFF, 0x75, 0x00 };
    hb_ble_adv_parse(twice, sizeof twice, &a);
    eq("the first manufacturer element wins", a.company_id, 0x004C);

    printf("test_ble_adv: %d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
