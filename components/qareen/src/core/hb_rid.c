#include "hb_rid.h"

#include <string.h>

/* The high nibble of a message's first octet is its type; the low nibble is the protocol version, which this decoder
 * records by ignoring it: a version this build does not know is still a message of a known type, and refusing the whole
 * pack over it would lose a position that is perfectly readable. */
#define MSG_TYPE(b) ((uint8_t)((b) >> 4))

#define T_BASIC_ID 0
#define T_LOCATION 1
#define T_SYSTEM 4
#define T_OPERATOR_ID 5

static uint16_t le16(const uint8_t *p) { return (uint16_t)(p[0] | ((uint16_t)p[1] << 8)); }

static int32_t le32(const uint8_t *p)
{
    const uint32_t u = (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
    return (int32_t)u;
}

/* An altitude is a uint16 in half-metres offset by -1000 m; the record keeps centimetres. An out-of-range raw value
 * cannot occur (the field is 16 bits and the mapping is total), which is why there is no clamp here - a clamp would be a
 * claim about the sender's intent that the bytes do not support. */
static int32_t alt_cm(uint16_t raw) { return ((int32_t)raw * 50) - 100000; }

/* A 20-octet identifier, copied under its own bound and terminated. F3411 pads with NULs; a pack that fills all 20 is
 * kept whole, and anything after the first NUL is dropped because the field is a C string on the page. */
static void copy_id(char *out, size_t cap, const uint8_t *p, size_t n)
{
    size_t k = 0;
    for (size_t i = 0; i < n && k + 1 < cap; i++) {
        if (p[i] == 0) break;
        out[k++] = (char)p[i];
    }
    out[k] = '\0';
}

/* Internal: the pack is decoded here and reached through the transport below. It is not public because nothing
 * outside this file calls it yet - the BLE transport that will is waiting on extended advertising - and a public
 * function with no caller is what check_callers refuses, correctly. */
static void hb_rid_parse(const uint8_t *data, size_t len, hb_rid_pack_t *out)
{
    if (!out) return;
    memset(out, 0, sizeof *out);
    out->complete = true;           /* an empty pack is a pack that ended on a boundary, not a truncated one */
    if (!data) return;

    for (size_t i = 0; i + HB_RID_MSG_SIZE <= len; i += HB_RID_MSG_SIZE) {
        const uint8_t *m = &data[i];
        const uint8_t type = MSG_TYPE(m[0]);
        out->messages++;

        switch (type) {
        case T_BASIC_ID:
            out->has_basic_id = true;
            out->id_type = (uint8_t)(m[1] & 0x0F);
            copy_id(out->uas_id, sizeof out->uas_id, &m[2], HB_RID_ID_LEN);
            break;
        case T_LOCATION:
            out->has_location = true;
            out->direction_deg2 = m[2];
            /* Speed is quarter-metres per second in the octet; 255 means "unknown" and is not a speed of 63.75 m/s,
             * so it is dropped rather than drawn as one. */
            out->speed_cms = (m[3] == 0xFF) ? 0 : (uint16_t)((uint16_t)m[3] * 25u);
            out->vspeed_cms = ((int32_t)m[4] - 63) * 50;
            out->lat_e7 = le32(&m[5]);
            out->lon_e7 = le32(&m[9]);
            out->alt_geo_cm = alt_cm(le16(&m[15]));
            out->height_cm = alt_cm(le16(&m[17]));
            break;
        case T_SYSTEM:
            /* The operator's position is only a position when the flags say it is one: bit 0 of the flags octet is the
             * operator location type, and a pack that carries the field without the flag is carrying a zero that would
             * draw as the Gulf of Guinea. */
            if (m[1] & 0x01) {
                out->has_operator = true;
                out->op_lat_e7 = le32(&m[2]);
                out->op_lon_e7 = le32(&m[6]);
            }
            break;
        case T_OPERATOR_ID:
            out->has_operator_id = true;
            copy_id(out->operator_id, sizeof out->operator_id, &m[2], HB_RID_ID_LEN);
            break;
        default:
            /* A type this decoder does not read - Authentication, Self-ID, or a type the standard does not define. It
             * was a whole message, so the pack is still complete. */
            break;
        }
    }

    /* The walk stops at the last whole message. Anything left over is a message that did not arrive in full, and that
     * is the one fact the page needs: the advertisement was seen, and what it said was cut off. */
    if (len % HB_RID_MSG_SIZE != 0) out->complete = false;
}

/* The Wi-Fi transport. The element walk is the one every beacon reader does, and it is written here rather than in the
 * page so the host can feed it a frame: a beacon is 36 octets of fixed fields (the 24-octet header, the 8-octet
 * timestamp, the interval and the capability) and then elements of [id][len][body], until the frame ends. */
#define ELEMENT_VENDOR 221
#define RID_OUI0 0xFA
#define RID_OUI1 0x0B
#define RID_OUI2 0xBC
#define RID_ELEMENT_TYPE 0x0D
#define BEACON_FIXED 36

bool hb_rid_from_beacon(const uint8_t *frame, size_t len, hb_rid_pack_t *out)
{
    if (!out) return false;
    memset(out, 0, sizeof *out);
    if (!frame || len <= BEACON_FIXED) return false;

    /* Only a beacon (subtype 8) and a probe response (subtype 5) carry the element a Remote ID message rides in. */
    const uint8_t subtype = (uint8_t)((frame[0] >> 4) & 0x0F);
    if (subtype != 8 && subtype != 5) return false;

    for (size_t i = BEACON_FIXED; i + 2 <= len;) {
        const uint8_t id = frame[i];
        const size_t elen = frame[i + 1];
        const size_t body = i + 2;
        /* An element whose body does not fit inside the frame ends the walk: the frame is what it is, and reading past
         * it would be reading whatever follows in memory. */
        if (body + elen > len) return false;
        if (id == ELEMENT_VENDOR && elen >= 4 && frame[body] == RID_OUI0 && frame[body + 1] == RID_OUI1 &&
            frame[body + 2] == RID_OUI2 && frame[body + 3] == RID_ELEMENT_TYPE) {
            hb_rid_parse(&frame[body + 4], elen - 4, out);
            return true;
        }
        i = body + elen;
    }
    return false;
}

const char *hb_rid_id_type_name(uint8_t type)
{
    switch (type) {
    case HB_RID_ID_SERIAL: return "serial";
    case HB_RID_ID_CAA: return "CAA registration";
    case HB_RID_ID_UUID: return "UUID";
    case HB_RID_ID_SESSION: return "session";
    default: return NULL;
    }
}
