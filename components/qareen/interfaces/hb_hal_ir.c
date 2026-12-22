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

/* The one function every IR transmission goes through. The gate is asked before
 * the radio is taken - here that happens inside hb_hal_radio_acquire, which
 * decides the effect with hb_gate_check_target before it hands out a lease, so a
 * refused transmit never takes the arbiter and the refusal a caller sees is the
 * gate's rather than "the radio is busy". The effect rides on the lease, so the
 * record names an IR transmit as an IR transmit. Asking the gate a second time
 * here would decide the same effect twice and write two records for one call.
 * C15 stays STUB: no board names an IR pin and nothing is emitted. */
static hb_result_t hb_hal_ir_send_nec_target(const hb_ir_target_t *target)
{
    if (!hb_ir_declaration_valid(hb_ir_declaration()) || !hb_ir_target_valid(target))
        return HB_ERR_ARG;
    if (hb_hal_radio_killed()) {
        HB_LOGW("ir", "transmit refused: radio killed (%s)", hb_hal_radio_kill_reason());
        return HB_ERR_BUSY;
    }
    /* Rate peek before the gate: a fast loop must not write an authorisation
     * record per attempt, and an attempt that never emits (no front end, encode
     * failure) must not consume the slot. The stamp is taken only at the point
     * of emission, which no board reaches yet. */
    const uint32_t now = now_ms();
    if (s_last_tx_ms && (int32_t)(now - s_last_tx_ms) < (int32_t)HB_IR_MIN_INTERVAL_MS)
        return HB_ERR_BUSY;

    hb_lease_t lease;
    hb_result_t r = hb_hal_radio_acquire("ir", HB_RADIO_IR, HB_EFFECT_IR_TX, 0, &lease);
    if (r == HB_ERR_PERM) {
        HB_LOGW("ir", "transmit refused by the gate");
        return HB_ERR_PERM;
    }
    if (r != HB_OK) return r;

    if (hb_hal_radio_killed()) {   /* kill may have landed during gate I/O */
        hb_effect_proof_t proof;
        hb_effect_proof_set(&proof, false, "nec-target", "radio killed");
        /* A9: the run's own failure is the answer here; a lost record cannot replace it. */
        (void)hb_effect_record(HB_EFFECT_IR_TX, 0, "ir", HB_ERR_BUSY, &proof);
        if (hb_hal_radio_release(&lease) != HB_OK)
            HB_LOGW("ir", "lease release refused after kill");
        return HB_ERR_BUSY;
    }

    char desc[48];
    hb_ir_target_describe(target, desc, sizeof desc);
    hb_effect_proof_t proof;
    memset(&proof, 0, sizeof proof);
    hb_effect_proof_set(&proof, false, "nec-target", desc);

    uint32_t durations[HB_IR_MAX_DURATIONS];
    if (hb_ir_encode_nec(target, durations, HB_IR_MAX_DURATIONS) == 0) {
        (void)hb_effect_record(HB_EFFECT_IR_TX, 0, "ir", HB_ERR_ARG, &proof);
        if (hb_hal_radio_release(&lease) != HB_OK)
            HB_LOGW("ir", "lease release refused after encode failure");
        return HB_ERR_ARG;
    }

    /* No front end is in the loop, so nothing was emitted and nothing was read
     * back. The outcome record carries the target descriptor and proved=false.
     * When a board names an IR pin and the RMT path lands, the proof becomes the
     * frame the detector decoded, not this sentence. */
    hb_effect_record(HB_EFFECT_IR_TX, 0, "ir", HB_ERR_NO_HW, &proof);
    HB_LOGW("ir", "no IR front end on this board; %s not emitted", desc);
    if (hb_hal_radio_release(&lease) != HB_OK)
        HB_LOGW("ir", "lease release refused after no-hardware outcome");
    return HB_ERR_NO_HW;
}

/* Q464 is the row this waits on: "C15 claims an IR transmit the app cannot reach". app_ir.c draws an IR page and the
 * page does not transmit - its own summary says so - so this function has no caller and C15 stays STUB. The row is what
 * turns it into a capability; the function is not kept in the hope that something finds it. */
hb_result_t hb_hal_ir_send_nec(uint16_t addr, uint8_t cmd)
{
    const hb_ir_target_t target = { .addr = addr, .cmd = cmd, .repeats = 1 };
    return hb_hal_ir_send_nec_target(&target);
}

