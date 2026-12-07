#include "hb_gate.h"
int main(void) {
    hb_effect_t e;
    __CPROVER_assume((unsigned)e < (unsigned)HB_EFFECT__COUNT);
    const char *cid = hb_gate_effect_claim(e);
    const hb_claim_t *cl = cid ? hb_claim_by_id(cid) : 0;
    __CPROVER_assume(cl != 0 && cl->decision == HB_DEC_REFUSED);
    hb_gate_inputs_t in;
    __CPROVER_assert(hb_gate_eval(e, &in) != HB_GATE_ALLOW, "SYM any refused class is not ALLOW");
    return 0;
}
