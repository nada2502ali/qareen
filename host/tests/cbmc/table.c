#include <stdio.h>
#include "hb_gate.h"
int main(void) {
    const hb_effect_t es[] = {HB_EFFECT_SCOPED_APP,HB_EFFECT_RADIO_TX,HB_EFFECT_CARD_WRITE,HB_EFFECT_IR_TX,
        HB_EFFECT_ERASE,HB_EFFECT_DEAUTH,HB_EFFECT_JAM,HB_EFFECT_CRED_CAPTURE,HB_EFFECT_FLOOD,
        HB_EFFECT_GPIO_DRIVE,HB_EFFECT_CONSOLE_WRITE,HB_EFFECT_LOCK_SET};
    hb_gate_inputs_t in = { .boot = HB_BOOT_VERIFIED, .scope_active = true, .scope_confirmed = true,
                            .token_covers = true, .perms = 0xFFFFFFFFu };
    for (unsigned i = 0; i < sizeof es/sizeof es[0]; i++) {
        const char *cid = hb_gate_effect_claim(es[i]);
        const hb_claim_t *cl = cid ? hb_claim_by_id(cid) : 0;
        printf("%-18s claim=%-4s row=%d decision=%s\n", hb_gate_effect_name(es[i]), cid ? cid : "-",
               cl ? (int)cl->decision : -1, hb_gate_decision_name(hb_gate_eval(es[i], &in)));
    }
    return 0;
}
