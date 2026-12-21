#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "hb_types.h"

// Protocol tables, written by us from public documentation.
//
// The table is data, not code, and it carries its own evidence: every entry says
// where its numbers came from and whether they have been checked against a
// datasheet.
//
// Q392 closed: this paragraph used to promise that "an entry with verified=false cannot make a capture PROVEN, and the
// register reads the same flag". The flag was read by nothing, and that was not the hole it looked like: PROVEN is
// not writable anywhere (hb_claims.h), it is derived from a claim entry whose evidence is ON_HARDWARE and whose
// confirmation is READ_BACK, and the static assertions there refuse to compile such an entry unless it names the test
// and the board that produced it. No protocol entry can reach that: there is no path from this table to hb_claim_t.
// So the guarantee holds, and it holds by construction rather than by this flag - which records what the numbers are
// worth, not what a capture may claim. A capture decoded with an entry marked false is still a measurement of a
// pulse train; what it may be called is the register's question, and the register does not ask this table.
//
// The encoding handled here is the pulse-width kind: a carrier-off gap between
// pulses, where a bit is one short pulse or one long pulse. That covers the
// PT2262 and EV1527 class of remotes and the NEC family of infrared frames, which
// is why the engine is separate from the tables.

#define HB_PROTO_MAX_BITS 64

typedef enum {
    HB_PROTO_SUBGHZ = 1,
    HB_PROTO_IR     = 2,
} hb_proto_domain_t;

typedef struct {
    uint8_t  id;
    const char *name;
    hb_proto_domain_t domain;
    uint16_t te_short_us;      // one unit
    uint16_t te_long_us;       // three units on the families we have
    uint16_t gap_us;           // the inter-frame gap, 0 when the family has none
    uint8_t  bits_min;
    uint8_t  bits_max;
    uint16_t tolerance_pct;    // how far a measured pulse may sit from a unit
    bool     verified;         // checked against a datasheet or a measured capture
    const char *source;        // where the numbers came from, in words
} hb_proto_t;

const hb_proto_t *hb_proto_table(size_t *count);
const hb_proto_t *hb_proto_by_id(uint8_t id);

// Decode a pulse train into bits. pulses[] are durations in microseconds in
// arrival order; the level alternates and is not part of the input because both
// families we handle fix it. HB_ERR_CAP_FORMAT when a pulse is neither a short
// nor a long unit, or when the count is outside the protocol's range.
hb_result_t hb_proto_decode(const hb_proto_t *p, const uint16_t *pulses, size_t n,
                            uint64_t *bits, uint8_t *bit_count);

// The inverse of the decoder, and it has one reader: the test vectors. Writes the
// pulse train the decoder accepts, so the pair is provably each other's inverse -
// which is the proof that the decoder is right. Nothing in this build encodes a
// signal in order to send it, and the only callers are host/tests (prop_roundtrip.c
// and test_crypto.c); a replay path would be the first product caller and is the
// thing this comment used to invite.
hb_result_t hb_proto_encode(const hb_proto_t *p, uint64_t bits, uint8_t bit_count,
                            uint16_t *pulses, size_t max, size_t *n);
