#include "hb_gate.h"
int main(void) {
    hb_gate_inputs_t in;
    __CPROVER_assert(hb_gate_eval(HB_EFFECT_RADIO_TX, &in) == HB_GATE_REFUSED_REGISTER,
                     "RADIO_TX is refused by the register for every input");
    return 0;
}
