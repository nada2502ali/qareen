#include "hb_gate.h"
static const hb_effect_t ALL_EFFECTS[] = {
    HB_EFFECT_SCOPED_APP, HB_EFFECT_RADIO_TX, HB_EFFECT_CARD_WRITE, HB_EFFECT_IR_TX,
    HB_EFFECT_ERASE, HB_EFFECT_DEAUTH, HB_EFFECT_JAM, HB_EFFECT_CRED_CAPTURE,
    HB_EFFECT_FLOOD, HB_EFFECT_GPIO_DRIVE, HB_EFFECT_CONSOLE_WRITE, HB_EFFECT_LOCK_SET,
};
int main(void)
{
    __CPROVER_assert(hb_gate_eval(HB_EFFECT_RADIO_TX, (const hb_gate_inputs_t *)0) != HB_GATE_ALLOW,
                     "P2 null input is not ALLOW");
    {
        hb_effect_t e;
        hb_gate_inputs_t in;
        __CPROVER_assume((unsigned)e >= (unsigned)HB_EFFECT__COUNT);
        __CPROVER_assert(hb_gate_eval(e, &in) != HB_GATE_ALLOW, "P3 out-of-range effect is not ALLOW");
    }
    for (unsigned i = 0; i < sizeof ALL_EFFECTS / sizeof ALL_EFFECTS[0]; i++) {
        const hb_effect_t e = ALL_EFFECTS[i];
        const char *cid = hb_gate_effect_claim(e);
        const hb_claim_t *cl = cid ? hb_claim_by_id(cid) : 0;
        if (!cl || cl->decision != HB_DEC_REFUSED) continue;
        hb_gate_inputs_t in;
        __CPROVER_assert(hb_gate_eval(e, &in) != HB_GATE_ALLOW, "P1 refused class is not ALLOW");
    }
    for (unsigned i = 0; i < sizeof ALL_EFFECTS / sizeof ALL_EFFECTS[0]; i++) {
        const hb_effect_t e = ALL_EFFECTS[i];
        { hb_gate_inputs_t in; __CPROVER_assume(!in.scope_active || !in.scope_confirmed);
          __CPROVER_assert(hb_gate_eval(e, &in) != HB_GATE_ALLOW, "P4 missing scope is not ALLOW"); }
        { hb_gate_inputs_t in; __CPROVER_assume(!in.token_covers);
          __CPROVER_assert(hb_gate_eval(e, &in) != HB_GATE_ALLOW, "P5 token not covering is not ALLOW"); }
        { hb_gate_inputs_t in; __CPROVER_assume(in.boot == HB_BOOT_REFUSED);
          __CPROVER_assert(hb_gate_eval(e, &in) != HB_GATE_ALLOW, "P6 disowned image is not ALLOW"); }
        { hb_gate_inputs_t in; const uint32_t need = hb_gate_effect_perm(e);
          __CPROVER_assume(need != 0 && (in.perms & need) != need);
          __CPROVER_assert(hb_gate_eval(e, &in) != HB_GATE_ALLOW, "P7 missing capability is not ALLOW"); }
        { hb_gate_inputs_t in; const hb_gate_decision_t d = hb_gate_eval(e, &in);
          if (d == HB_GATE_ALLOW) {
              const char *cid2 = hb_gate_effect_claim(e);
              const hb_claim_t *cl2 = cid2 ? hb_claim_by_id(cid2) : 0;
              const uint32_t need = hb_gate_effect_perm(e);
              __CPROVER_assert(in.scope_active && in.scope_confirmed, "P8a ALLOW implies confirmed scope");
              __CPROVER_assert(in.token_covers, "P8b ALLOW implies token covers");
              __CPROVER_assert(in.boot != HB_BOOT_REFUSED, "P8c ALLOW implies image not disowned");
              __CPROVER_assert(need == 0 || (in.perms & need) == need, "P8d ALLOW implies capability granted");
              __CPROVER_assert(!(cl2 && cl2->decision == HB_DEC_REFUSED), "P8e ALLOW implies class not refused");
          } }
    }
    return 0;
}
