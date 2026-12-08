#include "hb_hal.h"
#include "../src/core/hb_log.h"
#include "hb_gate.h"
#include "hb_effect.h"
// The IR path needs the RMT encoder plus a calibrated carrier on the target
// board; until that is verified on hardware the HAL reports no IR front end
// rather than pretending a capture or a transmission happened.
bool hb_hal_ir_present(void) { return false; }

hb_result_t hb_hal_ir_send_nec(uint16_t addr, uint8_t cmd)
{
    // The gate is asked here, at the one function every IR transmission goes
    // through, not at the call sites. A call site is a thing the next app
    // forgets; this is a thing no caller can get past.
    if (hb_gate_check(HB_EFFECT_IR_TX, HB_AUTH_SCOPE_TOKEN) != HB_GATE_ALLOW) {
        HB_LOGW("ir", "transmit refused by the gate");
        return HB_ERR_PERM;
    }
    (void)addr; (void)cmd;
    // No receiver is in the loop, so there is nothing to read back and the record
    // says proved=false. When the RMT encoder lands, the proof is the decoded
    // frame the receiver saw, not the fact that the call returned.
    const hb_effect_proof_t proof = { .proved = false, .kind = "", .value = "" };
    hb_effect_record(HB_EFFECT_IR_TX, 0, "ir", HB_ERR_NO_HW, &proof);
    HB_LOGW("ir", "no IR front end on this board");
    return HB_ERR_NO_HW;
}
