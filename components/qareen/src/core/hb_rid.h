#pragma once
/* A8: ASTM F3411 Remote ID, decoded once, in core, so the host can feed it a pack the sky did not send.
 *
 * A Remote ID "message pack" is a concatenation of fixed 25-byte messages. The first octet of each carries the message
 * type in its high nibble and the protocol version in its low nibble; the rest is that message's fields. This file
 * decodes the four that answer the page's question - Basic ID (0), Location/Vector (1), System (4) and Operator ID (5)
 * - and skips the rest without calling the pack incomplete, because a message this decoder does not read is not a
 * message that failed to arrive.
 *
 * The pack is written by whoever is flying, and it arrives over a radio: the length it claims and the length it has are
 * two different things. Every field below is read only when its message is wholly inside the bytes received, and a
 * pack that ends inside a message is reported as incomplete rather than dropped - "advert seen, message incomplete" is
 * the state A8 exists to draw, because a drone whose ID did not decode is the one worth looking at.
 *
 * The byte maps are F3411's, recorded here so a reader can check an offset against the standard instead of against this
 * decoder. They are the wire layout, not an interpretation:
 *
 *   Basic ID (0)        [0] type/version  [1] id type | ua type   [2..21] UAS ID, 20 octets, NUL padded
 *   Location/Vector (1) [0] type/version  [1] status flags       [2] direction (deg * 2)
 *                       [3] speed (m/s * 4)  [4] vertical speed (m/s * 2 + 63)
 *                       [5..8] latitude  (int32 LE, deg * 1e7)   [9..12] longitude (int32 LE, deg * 1e7)
 *                       [13..14] pressure altitude (uint16 LE, (raw * 0.5) - 1000 m)
 *                       [15..16] geodetic altitude (same encoding) [17..18] height AGL (same)
 *                       [19] horizontal | vertical accuracy  [20] baro | speed accuracy  [21] timestamp
 *   System (4)          [0] type/version  [1] flags
 *                       [2..5] operator latitude (int32 LE, deg * 1e7)  [6..9] operator longitude (same)
 *                       [10..11] area count  [12] area radius (m * 10)  [13..14] area ceiling  [15..16] area floor
 *                       [17] UA category | class  [18..19] operator altitude  [20] timestamp
 *   Operator ID (5)     [0] type/version  [1] operator id type  [2..21] operator ID, 20 octets
 *
 * Every altitude is stored here as centimetres and every speed as centimetres per second, so the arithmetic stays
 * integer and a page that prints metres divides once, at the point where it chooses the unit. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define HB_RID_MSG_SIZE 25
#define HB_RID_ID_LEN 20

/* F3411's Basic ID types, as the octet's low nibble names them. Kept as the standard's numbers so a reader can compare
 * against the document; the page draws the words. */
typedef enum {
    HB_RID_ID_NONE = 0,
    HB_RID_ID_SERIAL = 1,       /* the drone's serial number, the one that is registered to an operator */
    HB_RID_ID_CAA = 2,          /* the civil aviation authority's registration */
    HB_RID_ID_UUID = 3,         /* a UUID the operator was issued */
    HB_RID_ID_SESSION = 4       /* a session id, which identifies this flight and not the drone */
} hb_rid_id_type_t;

typedef struct {
    bool has_basic_id;
    uint8_t id_type;                    /* hb_rid_id_type_t */
    char uas_id[HB_RID_ID_LEN + 1];     /* the 20 octets, terminated; empty when the message carried none */

    bool has_location;
    int32_t lat_e7;                     /* degrees * 1e7, F3411's own unit */
    int32_t lon_e7;
    int32_t alt_geo_cm;                 /* geodetic altitude, centimetres */
    int32_t height_cm;                  /* height above the take-off point, centimetres */
    uint16_t speed_cms;                 /* ground speed, centimetres per second */
    int32_t vspeed_cms;                 /* vertical speed, signed, centimetres per second */
    uint8_t direction_deg2;             /* course over ground, degrees * 2 */

    bool has_operator;
    int32_t op_lat_e7;
    int32_t op_lon_e7;

    bool has_operator_id;
    char operator_id[HB_RID_ID_LEN + 1];

    uint8_t messages;                   /* messages walked, including the types this decoder does not read */
    bool complete;                      /* false when the pack ended inside a message */
} hb_rid_pack_t;

/* The Wi-Fi transport: a beacon or probe response carries Remote ID in a vendor-specific element (id 221) whose body
 * starts with OUI FA-0B-BC and the type octet 0x0D, and the message pack follows. Returns true when such an element
 * was found and decoded into `out`; false when the frame carries none, which is the ordinary case for every access
 * point in range. A frame that is not a beacon or probe response, or one whose elements do not fit inside it, returns
 * false rather than reading past what arrived. */
bool hb_rid_from_beacon(const uint8_t *frame, size_t len, hb_rid_pack_t *out);

/* The words for an ID type. An unknown octet returns NULL, and the page draws the number rather than a word it
 * invented. */
const char *hb_rid_id_type_name(uint8_t type);
