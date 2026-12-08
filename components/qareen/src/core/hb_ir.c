// Qareen IR (NEC) pure logic. See hb_ir.h. Author: Khawf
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
    if (!nonempty(decl->id)) return false;
    if ((decl->perms & HB_PERM_HW_IR) == 0u) return false;
    if (!decl->needs_scope) return false;   // TX without scope never ships
    if (!nonempty(decl->target_kind)) return false;
    if (decl->effect != HB_IR_EFFECT_VALUE) return false;
    if (!nonempty(decl->recorded_effect)) return false;
    return true;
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

    for (uint8_t r = 1; r < target->repeats; r++) {
        durations_us[i++] = HB_IR_REPEAT_GAP_US;
        durations_us[i++] = HB_IR_LEADER_MARK_US;
        durations_us[i++] = HB_IR_REPEAT_SPACE_US;
        durations_us[i++] = HB_IR_BIT_MARK_US;
    }
    return i;
}

// +/-25% window around a nominal duration, integer-only.
static bool near_us(uint32_t v, uint32_t nominal)
{
    return v >= nominal - nominal / 4u && v <= nominal + nominal / 4u;
}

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
        // Trailing group must be exactly gap + repeat code.
        if (n - i < 4u) return false;
        if (repeats >= HB_IR_MAX_REPEATS) return false;
        if (!near_us(durations_us[i], HB_IR_REPEAT_GAP_US)) return false;
        if (!near_us(durations_us[i + 1], HB_IR_LEADER_MARK_US)) return false;
        if (!near_us(durations_us[i + 2], HB_IR_REPEAT_SPACE_US)) return false;
        if (!near_us(durations_us[i + 3], HB_IR_BIT_MARK_US)) return false;
        i += 4;
        repeats++;
    }

    out->addr = (uint16_t)(bytes[0] | ((uint16_t)bytes[1] << 8));
    out->cmd = bytes[2];
    out->repeats = repeats;
    return true;
}

void hb_ir_detector_reset(hb_ir_detector_t *det)
{
    if (det == NULL) return;
    memset(det, 0, sizeof(*det));
}

bool hb_ir_detector_feed(hb_ir_detector_t *det,
                         const uint32_t *durations_us, size_t n)
{
    if (det == NULL) return false;
    hb_ir_target_t decoded;
    if (!hb_ir_decode_nec(durations_us, n, &decoded)) {
        det->rejected++;
        return false;
    }
    det->frames++;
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
