#include "hb_hal.h"
#include "../src/core/hb_log.h"
#include "hb_gate.h"
#include "hb_effect.h"
#include "hb_ir.h"
#include <string.h>
#ifndef HB_HOST_BUILD
#include "esp_timer.h"
#endif

_Static_assert(HB_IR_EFFECT_VALUE == HB_EFFECT_IR_TX,
               "hb_ir declaration effect must stay HB_EFFECT_IR_TX");

/* The IR path needs the RMT encoder plus a calibrated carrier and a named
 * pin on the target board. No profile names an IR pin yet, so the HAL
 * reports no IR front end rather than inventing one. The module logic,
 * declaration, gate path and detector are real and host-tested; the
 * emission is not, and claim C15 stays STUB until a board proves it. */
bool hb_hal_ir_present(void) { return false; }

#define HB_IR_MIN_INTERVAL_MS 250u
static uint32_t s_last_tx_ms;
static hb_ir_detector_t s_detector;

static uint32_t now_ms(void)
{
#ifdef HB_HOST_BUILD
    return 0;
#else
    return (uint32_t)(esp_timer_get_time() / 1000);
#endif
}

hb_result_t hb_hal_ir_send_nec_target(const hb_ir_target_t *target)
{
    if (!hb_ir_declaration_valid(hb_ir_declaration()) || !hb_ir_target_valid(target))
        return HB_ERR_ARG;
    if (hb_hal_radio_killed()) {
        HB_LOGW("ir", "transmit refused: radio killed (%s)", hb_hal_radio_kill_reason());
        return HB_ERR_BUSY;
    }
    hb_lease_t lease;
    hb_result_t r = hb_hal_radio_acquire("ir", HB_RADIO_IR, &lease);
    if (r != HB_OK) return r;

    /* The gate is asked here, at the one function every IR transmission goes
     * through, and it writes the authorisation record before the body: no
     * record, no transmission. The declaration says this module needs
     * HB_PERM_HW_IR and a confirmed scope, names a NEC target, and records
     * ir_tx; the gate checks the register, image, scope, token and grant. */
    if (hb_gate_check(HB_EFFECT_IR_TX, HB_AUTH_SCOPE_TOKEN) != HB_GATE_ALLOW) {
        HB_LOGW("ir", "transmit refused by the gate");
        hb_hal_radio_release(&lease);
        return HB_ERR_PERM;
    }

    char desc[48];
    hb_ir_target_describe(target, desc, sizeof desc);
    hb_effect_proof_t proof;
    memset(&proof, 0, sizeof proof);
    hb_effect_proof_set(&proof, false, "nec-target", desc);

    const uint32_t now = now_ms();
    if (s_last_tx_ms && now - s_last_tx_ms < HB_IR_MIN_INTERVAL_MS) {
        hb_effect_record(HB_EFFECT_IR_TX, 0, "ir", HB_ERR_BUSY, &proof);
        hb_hal_radio_release(&lease);
        return HB_ERR_BUSY;
    }
    s_last_tx_ms = now ? now : 1;

    uint32_t durations[HB_IR_MAX_DURATIONS];
    if (hb_ir_encode_nec(target, durations, HB_IR_MAX_DURATIONS) == 0) {
        hb_effect_record(HB_EFFECT_IR_TX, 0, "ir", HB_ERR_ARG, &proof);
        hb_hal_radio_release(&lease);
        return HB_ERR_ARG;
    }

    /* No front end is in the loop, so nothing was emitted and nothing was
     * read back. The outcome record carries the target descriptor and
     * proved=false. When a board names an IR pin and the RMT path lands,
     * the proof becomes the frame the detector decoded, not this sentence. */
    hb_effect_record(HB_EFFECT_IR_TX, 0, "ir", HB_ERR_NO_HW, &proof);
    HB_LOGW("ir", "no IR front end on this board; %s not emitted", desc);
    hb_hal_radio_release(&lease);
    return HB_ERR_NO_HW;
}

hb_result_t hb_hal_ir_send_nec(uint16_t addr, uint8_t cmd)
{
    const hb_ir_target_t target = { .addr = addr, .cmd = cmd, .repeats = 1 };
    return hb_hal_ir_send_nec_target(&target);
}

hb_result_t hb_hal_ir_detect_nec(const uint32_t *durations_us, size_t n,
                                 hb_ir_target_t *out)
{
    if (!durations_us || n == 0) return HB_ERR_ARG;
    if (!hb_ir_detector_feed(&s_detector, durations_us, n)) return HB_ERR_ARG;
    if (out) *out = s_detector.last;
    return HB_OK;
}

void hb_hal_ir_detector_snapshot(hb_ir_detector_t *out)
{
    if (out) *out = s_detector;
}
