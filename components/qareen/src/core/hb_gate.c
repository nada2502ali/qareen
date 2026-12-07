#include "hb_gate.h"
#include "hb_scope.h"
#include "hb_perm.h"
#include "hb_log.h"

static uint32_t s_refusals;

hb_gate_decision_t hb_gate_check(hb_effect_t e)
{
    char why[96];
    why[0] = '\0';
    const hb_gate_inputs_t in = {
        .boot = hb_boot_trust_state(why, sizeof why),
        .scope_active = hb_scope_active(),
        .scope_confirmed = hb_scope_confirmed(),
        .perms = hb_perm_granted(),
    };
    const hb_gate_decision_t d = hb_gate_eval(e, &in);
    if (d != HB_GATE_ALLOW) {
        s_refusals++;
        // The reason is logged, not just the verdict: a refusal nobody can
        // explain is indistinguishable from a bug.
        HB_LOGW("gate", "%s: %s%s%s", hb_gate_effect_name(e), hb_gate_decision_name(d),
                why[0] ? " - " : "", why);
    }
    return d;
}

uint32_t hb_gate_refusals(void) { return s_refusals; }
