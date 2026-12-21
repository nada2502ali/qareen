// Qareen IR (NEC) pure logic. No hardware, no ESP-IDF, no allocation.
//
// Claim "C15" (IR TRANSMIT) stays STUB: this module only encodes/decodes
// NEC timings and declares what a transmit would need. It proves nothing
// about any board IR pin or front end, and it never transmits by itself.
// The gated HAL path remains responsible for: scope check, evidence
// pre-record before TX, kill switch, and rate/duration caps. The caps
// that belong to the frame itself (repeats) are enforced here.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "hb_types.h"   // HB_PERM_HW_IR only; see note on effect below.

#define HB_IR_MAX_REPEATS 3u

// NEC timings, microseconds.
#define HB_IR_LEADER_MARK_US    9000u
#define HB_IR_LEADER_SPACE_US   4500u
#define HB_IR_REPEAT_SPACE_US   2250u
#define HB_IR_BIT_MARK_US        560u
#define HB_IR_ZERO_SPACE_US      560u
#define HB_IR_ONE_SPACE_US      1690u
#define HB_IR_REPEAT_PERIOD_US 110000u  // start-to-start, full frame and repeat codes

// Durations in one full NEC frame: leader pair + 32 bits x2 + final mark.
#define HB_IR_FRAME_DURATIONS 67u
// Worst case buffer: full frame + (gap + repeat code) per extra repeat.
#define HB_IR_MAX_DURATIONS \
    (HB_IR_FRAME_DURATIONS + (HB_IR_MAX_REPEATS - 1u) * 4u)

// A named IR target: one NEC address + command. No raw waveform, no
// arbitrary duration list crosses the gate; the target is the descriptor.
typedef struct {
    uint16_t addr;
    uint8_t  cmd;
    uint8_t  repeats;   // total frames, 1..HB_IR_MAX_REPEATS (cap)
} hb_ir_target_t;

// The four things an attack module must declare before the gate lets it
// near hardware: (a) permissions needed, (b) whether it needs scope,
// (c) its target kind, (d) the effect that gets recorded.
//
// effect is int, not hb_effect_t, on purpose: hb_gate.h drags in
// hb_boottrust.h and hb_claims.h, and this module must stay host-testable
// with only hb_types.h. The value is HB_EFFECT_IR_TX; the host test
// includes hb_gate.h and pins the equality, and integration should add
// _Static_assert(HB_IR_EFFECT_VALUE == HB_EFFECT_IR_TX, ...) at the
// first TU that includes both headers.
#define HB_IR_EFFECT_VALUE 3   // == HB_EFFECT_IR_TX in hb_gate.h

typedef struct {
    const char *id;
    uint32_t    perms;
    bool        needs_scope;
    const char *target_kind;
    int         effect;
    const char *recorded_effect;
} hb_ir_declaration_t;

const hb_ir_declaration_t *hb_ir_declaration(void);

// Fail-closed check: the declaration must match the canonical one exactly
// (id, perms, scope, target kind, effect, recorded effect). A shape-only
// check let a drifted declaration pass while gate and UI stayed hardcoded.
bool hb_ir_declaration_valid(const hb_ir_declaration_t *decl);

bool hb_ir_target_valid(const hb_ir_target_t *target);

// Encode into alternating mark/space durations (us), starting with a mark.
// Bytes: addr_lo, addr_hi, cmd, ~cmd, each LSB first (extended NEC: the
// address is a full 16 bits, so there is no inverse-address byte).
// repeats is the total frame count: frame 1 is the full frame; each extra
// repeat is the NEC repeat code (9000/2250/560) preceded by a gap sized
// so repeats start every 110 ms, as a held remote button behaves. Returns
// the number of
// durations written, or 0 on invalid target / insufficient buffer.
size_t hb_ir_encode_nec(const hb_ir_target_t *target,
                        uint32_t *durations_us, size_t max);

// Detector mirror of the encoder, shipped with the TX module: decode one
// full frame plus any trailing repeat codes, +/-25% timing tolerance.
// Validates the inverse command byte. On success out->repeats is the total
// frame count seen (1 + repeat codes). Returns false on any mismatch.
bool hb_ir_decode_nec(const uint32_t *durations_us, size_t n,
                      hb_ir_target_t *out);

typedef struct {
    uint32_t frames;     // successfully decoded frames fed
    uint32_t rejected;   // buffers that did not decode
    hb_ir_target_t last; // last successfully decoded target
} hb_ir_detector_t;

bool hb_ir_detector_feed(hb_ir_detector_t *det,
                         const uint32_t *durations_us, size_t n);

// Evidence proof value, e.g. "nec addr=0x1234 cmd=0x56 repeats=1".
// Always NUL-terminates when n > 0; a NULL/invalid target describes as
// "nec invalid" so a proof string is never empty or misleading.
void hb_ir_target_describe(const hb_ir_target_t *target, char *buf, size_t n);
