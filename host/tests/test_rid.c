// deps: ../../components/qareen/src/core/hb_rid.c
// A8: the Remote ID message pack. Every case here is a pack, built by the test at the byte offsets the header records,
// because the question is what the decoder does with bytes and not what a radio does with them: a whole pack decodes, a
// pack cut off inside a message is reported incomplete and keeps what it had, a type the decoder does not read does not
// make the pack incomplete, and the "unknown" speed is not a speed.
#include <stdio.h>
#include <string.h>
#include "hb_rid.h"

static int failures, checks;

static void ok(const char *what, bool cond)
{
    checks++;
    if (!cond) {
        failures++;
        printf("FAIL %s\n", what);
    }
}

static void eqi(const char *what, long got, long want)
{
    checks++;
    if (got != want) {
        failures++;
        printf("FAIL %s: got %ld, want %ld\n", what, got, want);
    }
}

static void eqs(const char *what, const char *got, const char *want)
{
    checks++;
    if (!got || strcmp(got, want) != 0) {
        failures++;
        printf("FAIL %s: got \"%s\", want \"%s\"\n", what, got ? got : "(null)", want);
    }
}

static void put32(uint8_t *p, int32_t v)
{
    const uint32_t u = (uint32_t)v;
    p[0] = (uint8_t)u;
    p[1] = (uint8_t)(u >> 8);
    p[2] = (uint8_t)(u >> 16);
    p[3] = (uint8_t)(u >> 24);
}

static void put16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}

/* Basic ID: type 0, version 2, id type serial, and a 20-octet UAS ID. */
static void basic_id(uint8_t *m, const char *id)
{
    memset(m, 0, HB_RID_MSG_SIZE);
    m[0] = (uint8_t)((0 << 4) | 2);
    m[1] = (uint8_t)HB_RID_ID_SERIAL;
    memcpy(&m[2], id, strlen(id));
}

/* Location/Vector: 51.5000000 N, 0.1200000 W, 300 m geodetic, 120 m above the take-off point, 12.5 m/s, +2.0 m/s. */
static void location(uint8_t *m)
{
    memset(m, 0, HB_RID_MSG_SIZE);
    m[0] = (uint8_t)((1 << 4) | 2);
    m[1] = 0x02;
    m[2] = 180;                                     /* 90 degrees */
    m[3] = 50;                                      /* 12.5 m/s */
    m[4] = (uint8_t)(63 + 4);                       /* +2.0 m/s */
    put32(&m[5], 515000000);                        /* 51.5 degrees * 1e7 */
    put32(&m[9], -1200000);                         /* -0.12 degrees * 1e7 */
    put16(&m[13], 2600);                            /* 2600 * 0.5 - 1000 = 300 m */
    put16(&m[15], 2600);
    put16(&m[17], 2400);                            /* 2400 * 0.5 - 1000 = 200 m */
}

/* System: operator position broadcast. */
static void system_msg(uint8_t *m)
{
    memset(m, 0, HB_RID_MSG_SIZE);
    m[0] = (uint8_t)((4 << 4) | 2);
    m[1] = 0x01;                                    /* operator location type: live GNSS */
    put32(&m[2], 515010000);
    put32(&m[6], -1201000);
}

/* Every case below is fed the way the device feeds the decoder: a beacon with the vendor element, because the pack
 * decoder is internal and the walk is the path the page takes. */
static bool feed(const uint8_t *pack, size_t len, hb_rid_pack_t *out)
{
    uint8_t frame[36 + 8 + 4 + 256];
    memset(frame, 0, sizeof frame);
    frame[0] = 0x80;                                /* management, beacon */
    size_t at = 36;
    frame[at++] = 0;
    frame[at++] = 4;
    memcpy(&frame[at], "drone", 4);
    at += 4;
    frame[at++] = 221;
    frame[at++] = (uint8_t)(4 + len);
    frame[at++] = 0xFA;
    frame[at++] = 0x0B;
    frame[at++] = 0xBC;
    frame[at++] = 0x0D;
    memcpy(&frame[at], pack, len);
    at += len;
    return hb_rid_from_beacon(frame, at, out);
}

int main(void)
{
    uint8_t pack[HB_RID_MSG_SIZE * 4];
    hb_rid_pack_t r;

    /* A whole pack: Basic ID, Location, System, Operator ID. */
    memset(pack, 0, sizeof pack);
    basic_id(&pack[0], "1596F3A2B7C94D01E5");
    location(&pack[HB_RID_MSG_SIZE]);
    system_msg(&pack[HB_RID_MSG_SIZE * 2]);
    memset(&pack[HB_RID_MSG_SIZE * 3], 0, HB_RID_MSG_SIZE);
    pack[HB_RID_MSG_SIZE * 3 + 0] = (uint8_t)((5 << 4) | 2);
    pack[HB_RID_MSG_SIZE * 3 + 1] = 1;
    memcpy(&pack[HB_RID_MSG_SIZE * 3 + 2], "op@example.test", 15);

    feed(pack, sizeof pack, &r);
    ok("a whole pack is complete", r.complete);
    eqi("and carries four messages", r.messages, 4);
    ok("the basic id is there", r.has_basic_id);
    eqi("and names the serial type", r.id_type, HB_RID_ID_SERIAL);
    eqs("and carries the UAS ID", r.uas_id, "1596F3A2B7C94D01E5");
    ok("the location is there", r.has_location);
    eqi("latitude, degrees * 1e7", r.lat_e7, 515000000);
    eqi("longitude, degrees * 1e7", r.lon_e7, -1200000);
    eqi("geodetic altitude in centimetres", r.alt_geo_cm, 30000);
    eqi("height above take-off in centimetres", r.height_cm, 20000);
    eqi("ground speed in centimetres per second", r.speed_cms, 1250);
    eqi("vertical speed in centimetres per second", r.vspeed_cms, 200);
    eqi("course over ground, degrees * 2", r.direction_deg2, 180);
    ok("the operator position is there", r.has_operator);
    eqi("operator latitude", r.op_lat_e7, 515010000);
    eqi("operator longitude", r.op_lon_e7, -1201000);
    ok("the operator id is there", r.has_operator_id);
    eqs("and carries the operator's string", r.operator_id, "op@example.test");

    /* The survey's broken case: the pack ends inside a message. What arrived is decoded, and the pack says it is
     * incomplete - the page draws "advert seen, message incomplete" from this and not from a log line. */
    feed(pack, HB_RID_MSG_SIZE + 9, &r);
    ok("a pack cut off inside a message is incomplete", !r.complete);
    eqi("and counts only the whole message it walked", r.messages, 1);
    ok("and keeps what that message said", r.has_basic_id);
    eqs("with the id it carried", r.uas_id, "1596F3A2B7C94D01E5");
    ok("and does not claim a location it never received", !r.has_location);

    /* A pack shorter than one message carries nothing and is not complete: zero bytes of a message is a message that
     * did not arrive, not a pack that ended. */
    feed(pack, 0, &r);
    ok("an empty pack is complete and empty", r.complete && r.messages == 0 && !r.has_basic_id);
    feed(pack, 24, &r);
    ok("24 bytes is a message that did not arrive", !r.complete && r.messages == 0);

    /* A type this decoder does not read: Self-ID (3). It was a whole message, so the pack is still complete, and a
     * pack of nothing but unknown types is complete with nothing in it. */
    uint8_t selfid[HB_RID_MSG_SIZE];
    memset(selfid, 0, sizeof selfid);
    selfid[0] = (uint8_t)((3 << 4) | 2);
    feed(selfid, sizeof selfid, &r);
    ok("a message type this build does not read does not make the pack incomplete", r.complete);
    eqi("and it is still counted as a message", r.messages, 1);
    ok("and it fills no field", !r.has_basic_id && !r.has_location && !r.has_operator);

    /* The speed octet's 255 means "unknown". Drawing it as 63.75 m/s would be a number the drone did not send. */
    uint8_t loc[HB_RID_MSG_SIZE];
    location(loc);
    loc[3] = 0xFF;
    feed(loc, sizeof loc, &r);
    ok("an unknown speed is not drawn as a speed", r.speed_cms == 0);

    /* A System message without the operator-location flag carries zeros in the fields, and a zero position is the Gulf
     * of Guinea: the flag decides whether the field is a position at all. */
    uint8_t sys[HB_RID_MSG_SIZE];
    system_msg(sys);
    sys[1] = 0x00;
    feed(sys, sizeof sys, &r);
    ok("an operator position without its flag is not a position", !r.has_operator);

    /* The words for the ID types, and no word for one the standard does not define. */
    eqs("the serial type has a word", hb_rid_id_type_name(HB_RID_ID_SERIAL), "serial");
    ok("an undefined id type has none", hb_rid_id_type_name(9) == NULL);

    /* The Wi-Fi transport: the same pack, carried in a beacon's vendor element. The frame is built the way a beacon is
     * built - 36 octets of fixed fields, then [id][len][body] - so the walk is tested against the shape it will meet. */
    uint8_t beacon[36 + 8 + 4 + sizeof pack];
    memset(beacon, 0, sizeof beacon);
    beacon[0] = 0x80;                               /* management, beacon */
    size_t at = 36;
    beacon[at++] = 0;                               /* SSID element */
    beacon[at++] = 4;
    memcpy(&beacon[at], "drone", 4);
    at += 4;
    beacon[at++] = 221;                             /* vendor specific */
    beacon[at++] = (uint8_t)(4 + sizeof pack);
    beacon[at++] = 0xFA;
    beacon[at++] = 0x0B;
    beacon[at++] = 0xBC;
    beacon[at++] = 0x0D;
    memcpy(&beacon[at], pack, sizeof pack);
    at += sizeof pack;

    hb_rid_pack_t b;
    ok("a beacon carrying a Remote ID element is found", hb_rid_from_beacon(beacon, at, &b));
    ok("and decodes the pack it carries", b.complete && b.has_basic_id && b.has_location);
    eqs("with the id the pack named", b.uas_id, "1596F3A2B7C94D01E5");

    /* Every access point in range is a beacon without that element, and that is not an error: it is the ordinary case
     * the page must stay quiet about. */
    ok("a beacon without the element carries no pack", !hb_rid_from_beacon(beacon, 36 + 8, &b));

    /* A probe request is a frame the monitor sees and not a frame Remote ID rides in. */
    uint8_t probe[sizeof beacon];
    memcpy(probe, beacon, at);
    probe[0] = 0x40;
    ok("a probe request is not a beacon", !hb_rid_from_beacon(probe, at, &b));

    /* An element that claims more body than the frame holds: the walk refuses rather than reading past the frame. */
    uint8_t cut[sizeof beacon];
    memcpy(cut, beacon, at);
    cut[36 + 6 + 1] = 200;
    ok("an element that overruns the frame is refused", !hb_rid_from_beacon(cut, at, &b));

    printf("test_rid: %d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
