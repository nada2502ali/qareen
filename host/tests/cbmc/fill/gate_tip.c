#include "hb_gate.h"
static const hb_effect_t E[] = { HB_EFFECT_SCOPED_APP, HB_EFFECT_RADIO_TX, HB_EFFECT_CARD_WRITE,
  HB_EFFECT_IR_TX, HB_EFFECT_ERASE, HB_EFFECT_DEAUTH, HB_EFFECT_JAM, HB_EFFECT_CRED_CAPTURE,
  HB_EFFECT_FLOOD, HB_EFFECT_GPIO_DRIVE, HB_EFFECT_CONSOLE_WRITE, HB_EFFECT_LOCK_SET };
int main(void) {
    hb_effect_t e; hb_gate_inputs_t in;
    __CPROVER_assume((unsigned)e < (unsigned)HB_EFFECT__COUNT);
    const char *cid = hb_gate_effect_claim(e);
    const hb_claim_t *cl = cid ? hb_claim_by_id(cid) : 0;
    __CPROVER_assume(cl != 0 && cl->decision == HB_DEC_REFUSED);
    __CPROVER_assert(hb_gate_eval(e, &in) != HB_GATE_ALLOW, "P1 refused class never ALLOW");
    for (unsigned i = 0; i < sizeof E/sizeof E[0]; i++) {
        hb_gate_inputs_t x;
        __CPROVER_assume(x.boot == HB_BOOT_UNVERIFIABLE);
        __CPROVER_assert(hb_gate_eval(E[i], &x) != HB_GATE_ALLOW, "P9 UNVERIFIABLE image is refused");
    }
    { hb_gate_inputs_t x; __CPROVER_assume(!x.scope_active || !x.scope_confirmed);
      __CPROVER_assert(hb_gate_eval(HB_EFFECT_SCOPED_APP, &x) != HB_GATE_ALLOW, "P4 no scope is refused"); }
    { hb_gate_inputs_t x; __CPROVER_assume(!x.token_covers);
      __CPROVER_assert(hb_gate_eval(HB_EFFECT_SCOPED_APP, &x) != HB_GATE_ALLOW, "P5 token not covering is refused"); }
    return 0;
}
