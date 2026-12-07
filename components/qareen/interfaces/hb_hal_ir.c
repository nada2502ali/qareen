#include "hb_hal.h"
#include "hb_log.h"
// The IR path needs the RMT encoder plus a calibrated carrier on the target
// board; until that is verified on hardware the HAL reports no IR front end
// rather than pretending a capture or a transmission happened.
bool hb_hal_ir_present(void) { return false; }

hb_result_t hb_hal_ir_send_nec(uint16_t addr, uint8_t cmd)
{
    (void)addr; (void)cmd;
    HB_LOGW("ir", "no IR front end on this board");
    return HB_ERR_NO_HW;
}
