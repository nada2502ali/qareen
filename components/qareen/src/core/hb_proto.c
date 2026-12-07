#include "hb_proto.h"
#include "hb_store.h"   // the shared format and room errors
#include <string.h>

// Every entry below is a rewrite from public documentation of the protocol, not
// from any firmware's table. None of them is verified yet: no board has measured
// one, and no datasheet has been checked against these numbers, so verified is
// false on all of them and the register must keep any capture decoded with them
// UNPROVEN until it is.
static const hb_proto_t TABLE[] = {
    { 1, "PT2262-class", HB_PROTO_SUBGHZ, 350, 1050, 10500, 24, 24, 25, false,
      "pulse-width remote, timing from public protocol documentation, unverified" },
    { 2, "EV1527-class", HB_PROTO_SUBGHZ, 350, 1050, 10500, 24, 24, 25, false,
      "pulse-width remote with a 20-bit address, timing unverified" },
    { 3, "NEC",         HB_PROTO_IR,      560, 1690, 40000, 32, 32, 25, false,
      "infrared, leader and bit timing from public protocol documentation, unverified" },
};

const hb_proto_t *hb_proto_table(size_t *count)
{
    if (count) *count = sizeof TABLE / sizeof TABLE[0];
    return TABLE;
}

const hb_proto_t *hb_proto_by_id(uint8_t id)
{
    for (size_t i = 0; i < sizeof TABLE / sizeof TABLE[0]; i++)
        if (TABLE[i].id == id) return &TABLE[i];
    return NULL;
}

static bool near(uint32_t got, uint32_t want, uint16_t pct)
{
    if (!want) return false;
    uint32_t tol = (want * pct) / 100u;
    return got + tol >= want && got <= want + tol;
}

hb_result_t hb_proto_decode(const hb_proto_t *p, const uint16_t *pulses, size_t n,
                            uint64_t *bits, uint8_t *bit_count)
{
    if (!p || !pulses || !bits || !bit_count) return HB_ERR_ARG;
    if (n < p->bits_min || n > p->bits_max) return HB_ERR_CAP_FORMAT;
    uint64_t v = 0;
    for (size_t i = 0; i < n; i++) {
        v <<= 1;
        if (near(pulses[i], p->te_long_us, p->tolerance_pct)) {
            v |= 1;
        } else if (!near(pulses[i], p->te_short_us, p->tolerance_pct)) {
            // A pulse that is neither unit is not a frame from this protocol. It
            // is refused rather than rounded to the nearest one.
            return HB_ERR_CAP_FORMAT;
        }
    }
    *bits = v;
    *bit_count = (uint8_t)n;
    return HB_OK;
}

hb_result_t hb_proto_encode(const hb_proto_t *p, uint64_t bits, uint8_t bit_count,
                            uint16_t *pulses, size_t max, size_t *n)
{
    if (!p || !pulses || !n) return HB_ERR_ARG;
    if (bit_count < p->bits_min || bit_count > p->bits_max) return HB_ERR_CAP_FORMAT;
    if (max < bit_count) return HB_ERR_CAP_ROOM;
    for (uint8_t i = 0; i < bit_count; i++) {
        uint8_t shift = (uint8_t)(bit_count - 1 - i);
        bool one = ((bits >> shift) & 1u) != 0;
        pulses[i] = one ? p->te_long_us : p->te_short_us;
    }
    *n = bit_count;
    return HB_OK;
}
