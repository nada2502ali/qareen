// Qareen IR (extended NEC) pure logic. See hb_ir.h.
#include "hb_ir.h"
#include <stdio.h>
#include <string.h>

static const hb_ir_declaration_t s_declaration = {
    .id              = "ir_nec_tx",
    .perms           = HB_PERM_HW_IR,
    .needs_scope     = true,
    .target_kind     = "nec:addr+cmd",
    .effect          = HB_IR_EFFECT_VALUE,   // HB_EFFECT_IR_TX
    .recorded_effect = "ir_tx",
};

const hb_ir_declaration_t *hb_ir_declaration(void)
{
    return &s_declaration;
}

static bool nonempty(const char *s)
{
    return s != NULL && s[0] != '\0';
}

bool hb_ir_declaration_valid(const hb_ir_declaration_t *decl)
{
    if (decl == NULL) return false;
    const hb_ir_declaration_t *want = &s_declaration;
    return nonempty(decl->id) && strcmp(decl->id, want->id) == 0 &&
           decl->perms == want->perms &&   /* exactly HW_IR, no extra perms */
           decl->needs_scope == want->needs_scope &&
           nonempty(decl->target_kind) &&
           strcmp(decl->target_kind, want->target_kind) == 0 &&
           decl->effect == want->effect &&
           nonempty(decl->recorded_effect) &&
           strcmp(decl->recorded_effect, want->recorded_effect) == 0;
}

bool hb_ir_target_valid(const hb_ir_target_t *target)
{
    if (target == NULL) return false;
    // Any addr/cmd is a legitimate NEC target; the cap is on repeats,
    // which bounds airtime per gated call.
    return target->repeats >= 1u && target->repeats <= HB_IR_MAX_REPEATS;
}

size_t hb_ir_encode_nec(const hb_ir_target_t *target,
                        uint32_t *durations_us, size_t max)
{
    if (!hb_ir_target_valid(target) || durations_us == NULL) return 0;

    size_t need = HB_IR_FRAME_DURATIONS
                + (size_t)(target->repeats - 1u) * 4u;
    if (max < need) return 0;

    const uint8_t bytes[4] = {
        (uint8_t)(target->addr & 0xFFu),
        (uint8_t)(target->addr >> 8),
        target->cmd,
        (uint8_t)~target->cmd,
    };

    size_t i = 0;
    durations_us[i++] = HB_IR_LEADER_MARK_US;
    durations_us[i++] = HB_IR_LEADER_SPACE_US;
    for (int b = 0; b < 4; b++) {
        for (int bit = 0; bit < 8; bit++) {
            durations_us[i++] = HB_IR_BIT_MARK_US;
            durations_us[i++] = ((bytes[b] >> bit) & 1u)
                              ? HB_IR_ONE_SPACE_US : HB_IR_ZERO_SPACE_US;
        }
    }
    durations_us[i++] = HB_IR_BIT_MARK_US;   // final mark

    /* Gap sized from what preceded it so each repeat starts 110 ms after
     * the previous start. A fixed 40 ms gap made the period 99-117 ms
     * depending on the command bits, which real receivers reject. */
    uint32_t frame_us = 0;
    for (size_t k = 0; k < i; k++) frame_us += durations_us[k];
    uint32_t prev_us = frame_us;
    for (uint8_t r = 1; r < target->repeats; r++) {
        durations_us[i++] = HB_IR_REPEAT_PERIOD_US - prev_us;
        durations_us[i++] = HB_IR_LEADER_MARK_US;
        durations_us[i++] = HB_IR_REPEAT_SPACE_US;
        durations_us[i++] = HB_IR_BIT_MARK_US;
        prev_us = HB_IR_LEADER_MARK_US + HB_IR_REPEAT_SPACE_US + HB_IR_BIT_MARK_US;
    }
    return i;
}

// +/-25% window around a nominal duration, integer-only.
static bool near_us(uint32_t v, uint32_t nominal)
{
    return v >= nominal - nominal / 4u && v <= nominal + nominal / 4u;
}

/* Exercised by host/tests/test_ir.c, drawn by nothing: the receive side of the IR capability, which waits on the same
 * row as the transmitter - Q464, "C15 claims an IR transmit the app cannot reach". A test is not a caller, so this
 * sentence is what says why the function is here rather than in a drawer. */
bool hb_ir_decode_nec(const uint32_t *durations_us, size_t n,
                      hb_ir_target_t *out)
{
    if (durations_us == NULL || out == NULL) return false;
    if (n < HB_IR_FRAME_DURATIONS) return false;
    if (!near_us(durations_us[0], HB_IR_LEADER_MARK_US)) return false;
    if (!near_us(durations_us[1], HB_IR_LEADER_SPACE_US)) return false;

    uint8_t bytes[4] = {0, 0, 0, 0};
    size_t i = 2;
    for (int b = 0; b < 4; b++) {
        for (int bit = 0; bit < 8; bit++) {
            if (!near_us(durations_us[i], HB_IR_BIT_MARK_US)) return false;
            uint32_t space = durations_us[i + 1];
            if (near_us(space, HB_IR_ONE_SPACE_US)) {
                bytes[b] |= (uint8_t)(1u << bit);
            } else if (!near_us(space, HB_IR_ZERO_SPACE_US)) {
                return false;
            }
            i += 2;
        }
    }
    if (!near_us(durations_us[i], HB_IR_BIT_MARK_US)) return false;
    i++;

    if (bytes[3] != (uint8_t)~bytes[2]) return false;   // inverse cmd

    uint8_t repeats = 1;
    while (i < n) {
        if (n - i == 1u) break;   /* trailing idle space after the last mark */
        if (n - i < 4u) return false;
        /* First gap follows a full frame (~40 ms); later gaps follow a
         * repeat code (~98 ms). Both aim at a 110 ms start-to-start. */
        const uint32_t gap = durations_us[i];
        const bool gap_ok = repeats == 1 ? (gap >= 25000u && gap <= 65000u)
                                         : (gap >= 70000u && gap <= 130000u);
        if (!gap_ok) return false;
        if (!near_us(durations_us[i + 1], HB_IR_LEADER_MARK_US)) return false;
        if (!near_us(durations_us[i + 2], HB_IR_REPEAT_SPACE_US)) return false;
        if (!near_us(durations_us[i + 3], HB_IR_BIT_MARK_US)) return false;
        i += 4;
        if (repeats < HB_IR_MAX_REPEATS) repeats++;  /* saturate, do not refuse */
    }

    out->addr = (uint16_t)(bytes[0] | ((uint16_t)bytes[1] << 8));
    out->cmd = bytes[2];
    out->repeats = repeats;
    return true;
}

/* Exercised by host/tests/test_ir.c, drawn by nothing - the same row and the same reason as hb_ir_decode_nec above. */
bool hb_ir_detector_feed(hb_ir_detector_t *det,
                         const uint32_t *durations_us, size_t n)
{
    if (det == NULL) return false;
    hb_ir_target_t decoded;
    if (!hb_ir_decode_nec(durations_us, n, &decoded)) {
        if (det->rejected < UINT32_MAX) det->rejected++;
        return false;
    }
    if (det->frames < UINT32_MAX) det->frames++;
    det->last = decoded;
    return true;
}

void hb_ir_target_describe(const hb_ir_target_t *target, char *buf, size_t n)
{
    if (buf == NULL || n == 0) return;
    if (!hb_ir_target_valid(target)) {
        (void)snprintf(buf, n, "nec invalid");
        return;
    }
    (void)snprintf(buf, n, "nec addr=0x%04x cmd=0x%02x repeats=%u",
                   (unsigned)target->addr, (unsigned)target->cmd,
                   (unsigned)target->repeats);
}
