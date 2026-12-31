#include "hb_gate.h"
#include "hb_claims.h"

/* Q353 closed: an authority input is exactly the kind of thing a proof assumes rather than exercises. This one runs
 * over every effect in the table and offers the wrong authority on purpose, and requires the refusal. It is
 * also where the ordering claim is measured: an effect the register refuses must reach REFUSED_REGISTER
 * whatever authority is offered, so neither property can be satisfied by accident. */
int main(void)
{
    hb_effect_t e;
    __CPROVER_assume((unsigned)e < (unsigned)HB_EFFECT__COUNT);

    const char *cid = hb_gate_effect_claim(e);
    const hb_claim_t *cl = cid ? hb_claim_by_id(cid) : NULL;
    /* A row whose code is absent refuses exactly as a refused row does (hb_gate.h, hb_gate_eval's register block),
     * and this proof counted only HB_DEC_REFUSED - so on 2026-12-22 it found a counterexample on C13, "SUB-GHZ
     * TRANSMIT", whose decision is HB_DEC_ABSENT: the gate answered REFUSED_REGISTER where the proof's own guard had
     * decided the row was not refused and demanded REFUSED_AUTHORITY. The gate was right and the model was narrow.
     * Both decisions are the register's refusal, so both are in the predicate. */
    const int refused_by_register = (cl != NULL) &&
        (cl->decision == HB_DEC_REFUSED || cl->decision == HB_DEC_ABSENT);
    const uint32_t accepted = hb_gate_effect_authorities(e);

    hb_gate_inputs_t in;
    memset(&in, 0, sizeof in);
    in.boot = HB_BOOT_VERIFIED;
    in.scope_active = true;
    in.scope_confirmed = true;
    in.token_covers = true;
    in.perms = 0xffffffffu;
    /* The target is the second fact a probe needs, and this proof is about the authority: the address is named here
     * so that a refusal below is the authority's. A4 asserts the other half on its own, so naming it here cannot hide
     * an effect that stopped needing the address it acts on. */
    in.target_named = true;

    /* The ordering: the register comes first, whatever authority is offered. */
    if (refused_by_register) {
        in.authority = HB_AUTH_NONE;
        __CPROVER_assert(hb_gate_eval(e, &in) == HB_GATE_REFUSED_REGISTER,
                         "A0a a refused class refuses with no authority");
        in.authority = HB_AUTH_SCOPE_TOKEN;
        __CPROVER_assert(hb_gate_eval(e, &in) == HB_GATE_REFUSED_REGISTER,
                         "A0b a refused class refuses the authority it declares");
        in.authority = HB_AUTH_MANAGEMENT_TOKEN;
        __CPROVER_assert(hb_gate_eval(e, &in) == HB_GATE_REFUSED_REGISTER,
                         "A0c a refused class refuses the management token");
    }

    /* No authority offered: every effect that declares one refuses, and says which fact it is. */
    if (!refused_by_register && accepted != 0) {
        in.authority = HB_AUTH_NONE;
        __CPROVER_assert(hb_gate_eval(e, &in) == HB_GATE_REFUSED_AUTHORITY,
                         "A1 no authority is refused as an authority wherever one is declared");
    }

    /* The management token offered where the effect does not accept it. */
    /* A row of HB_AUTH_NONE declares that the effect's authority is not a token at all, so it is excluded
     * here: there is nothing for the management token to be wrong about. */
    if (!refused_by_register && accepted != 0 && (accepted & HB_AUTH_MANAGEMENT_TOKEN) == 0) {
        in.authority = HB_AUTH_MANAGEMENT_TOKEN;
        __CPROVER_assert(hb_gate_eval(e, &in) == HB_GATE_REFUSED_AUTHORITY,
                         "A2 an authority an effect does not accept is refused as an authority");
    }

    /* And an accepted authority on an effect the register does not refuse still allows, so A1 and A2 cannot
     * be satisfied by a gate that refuses everything. */
    if (!refused_by_register && accepted == HB_AUTH_SCOPE_TOKEN) {
        in.authority = HB_AUTH_SCOPE_TOKEN;
        __CPROVER_assert(hb_gate_eval(e, &in) == HB_GATE_ALLOW,
                         "A3 an accepted authority on an unrefused effect allows");
    }

    /* A4: the target is not the authority's business. A probe acts on another host, so with a token that covers and
     * no address named the gate refuses the target, and says so with a decision of its own - not as an authority
     * refusal, which would send a reader to the token, and not as an allow, which would be a probe of nothing. */
    if (!refused_by_register && (accepted & HB_AUTH_SCOPE_TOKEN) && hb_gate_effect_needs_target(e)) {
        in.authority = HB_AUTH_SCOPE_TOKEN;
        in.target_named = false;
        __CPROVER_assert(hb_gate_eval(e, &in) == HB_GATE_REFUSED_NO_TARGET,
                         "A4 an effect that needs a target refuses when none is named");
        in.target_named = true;
    }
    return 0;
}
