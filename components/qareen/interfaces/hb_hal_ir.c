#include "hb_hal.h"
#include "../src/core/hb_log.h"
#include "hb_gate.h"
#include "hb_effect.h"
#include "hb_ir.h"
#include <string.h>
#ifdef HB_HOST_BUILD
#include <time.h>
#endif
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
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint32_t)(ts.tv_sec * 1000 + ts.tv_nsec / 1000000);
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
    /* Rate peek before the gate: a fast loop must not write an
     * authorisation record per attempt, and an attempt that never emits
     * (no front end, encode failure) must not consume the slot. The stamp
     * is taken only at the point of emission, which no board reaches yet. */
    const uint32_t now = now_ms();
    if (s_last_tx_ms && (int32_t)(now - s_last_tx_ms) < (int32_t)HB_IR_MIN_INTERVAL_MS)
        return HB_ERR_BUSY;

    /* The gate is asked first, at the one function every IR transmission goes
     * through, and it writes the authorisation record before the body. The
     * order is the point: a lease taken before the gate turns a permission
     * refusal into "the radio is busy", leaves the gate unasked, and takes the
     * arbiter away from a monitor that is lawfully listening for a call that was
     * never going to transmit. The target descriptor is bound into that
     * authorisation record, so authorisation and outcome name the same
     * nec:addr+cmd target. The declaration says this module needs
     * HB_PERM_HW_IR and a confirmed scope, names a NEC target, and records
     * ir_tx; the gate checks the register, image, scope, token and grant.
     * C15 stays STUB: no board names an IR pin and nothing is emitted. */
    char desc[48];
    hb_ir_target_describe(target, desc, sizeof desc);
    if (hb_gate_check_desc(HB_EFFECT_IR_TX, HB_AUTH_SCOPE_TOKEN, desc) != HB_GATE_ALLOW) {
        HB_LOGW("ir", "transmit refused by the gate");
        return HB_ERR_PERM;
    }

    hb_lease_t lease;
    hb_result_t r = hb_hal_radio_acquire("ir", HB_RADIO_IR, &lease);
    if (r != HB_OK) return r;

    hb_effect_proof_t proof;
    memset(&proof, 0, sizeof proof);
    hb_effect_proof_set(&proof, false, "nec-target", desc);

    if (hb_hal_radio_killed()) {   /* kill may have landed during gate I/O */
        hb_effect_record(HB_EFFECT_IR_TX, 0, "ir", HB_ERR_BUSY, &proof);
        if (hb_hal_radio_release(&lease) != HB_OK)
            HB_LOGW("ir", "lease release refused after kill");
        return HB_ERR_BUSY;
    }

    uint32_t durations[HB_IR_MAX_DURATIONS];
    if (hb_ir_encode_nec(target, durations, HB_IR_MAX_DURATIONS) == 0) {
        hb_effect_record(HB_EFFECT_IR_TX, 0, "ir", HB_ERR_ARG, &proof);
        if (hb_hal_radio_release(&lease) != HB_OK)
            HB_LOGW("ir", "lease release refused after encode failure");
        return HB_ERR_ARG;
    }

    /* No front end is in the loop, so nothing was emitted and nothing was
     * read back. The outcome record carries the target descriptor and
     * proved=false. When a board names an IR pin and the RMT path lands,
     * the proof becomes the frame the detector decoded, not this sentence. */
    hb_effect_record(HB_EFFECT_IR_TX, 0, "ir", HB_ERR_NO_HW, &proof);
    HB_LOGW("ir", "no IR front end on this board; %s not emitted", desc);
    if (hb_hal_radio_release(&lease) != HB_OK)
        HB_LOGW("ir", "lease release refused after no-hardware outcome");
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
    hb_ir_target_t decoded;
    const bool ok = hb_ir_decode_nec(durations_us, n, &decoded);
    if (!hb_ir_detector_feed(&s_detector, durations_us, n) || !ok) return HB_ERR_ARG;
    if (out) *out = decoded;
    return HB_OK;
}

void hb_hal_ir_detector_snapshot(hb_ir_detector_t *out)
{
    if (out) *out = s_detector;
}
