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
