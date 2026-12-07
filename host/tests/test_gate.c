// deps: (none: the test carries its own vectors)
// Host tests for the one gate. Every refusal path gets a vector, and the
// ordering test is the important one: a class the register refuses stays refused
// on a device with a confirmed scope, a granted capability and a verified image.
// A gate that only refuses when something else is missing has not been tested.
#include <stdio.h>
#include <string.h>
#include "hb_gate.h"

static int failures, checks;

static void expect(const char *what, hb_gate_decision_t got, hb_gate_decision_t want)
{
    checks++;
    if (got != want) {
        failures++;
        printf("FAIL %s: got %s, want %s\n", what, hb_gate_decision_name(got),
               hb_gate_decision_name(want));
    }
}

static hb_gate_inputs_t full(void)
{
    hb_gate_inputs_t in;
    in.boot = HB_BOOT_VERIFIED;
    in.scope_active = true;
    in.scope_confirmed = true;
    in.token_covers = true;
    in.perms = HB_PERM_ALL;
    return in;
}

int main(void)
{
    hb_gate_inputs_t in = full();
    expect("scoped app, everything granted", hb_gate_eval(HB_EFFECT_SCOPED_APP, &in), HB_GATE_ALLOW);
    // Sub-GHz transmit is a refused row now, so the gate refuses it on a fully
    // authorised device. This vector is the reason the register check comes
    // first; if it ever passes, the ordering has moved.
    expect("radio tx, everything granted", hb_gate_eval(HB_EFFECT_RADIO_TX, &in),
           HB_GATE_REFUSED_REGISTER);
    expect("card write, everything granted", hb_gate_eval(HB_EFFECT_CARD_WRITE, &in), HB_GATE_ALLOW);

    // A class the register refuses is refused even here.
    expect("deauth on a fully authorised device", hb_gate_eval(HB_EFFECT_DEAUTH, &in),
           HB_GATE_REFUSED_REGISTER);
    expect("jamming on a fully authorised device", hb_gate_eval(HB_EFFECT_JAM, &in),
           HB_GATE_REFUSED_REGISTER);
    expect("credential capture on a fully authorised device",
           hb_gate_eval(HB_EFFECT_CRED_CAPTURE, &in), HB_GATE_REFUSED_REGISTER);
    expect("flood on a fully authorised device", hb_gate_eval(HB_EFFECT_FLOOD, &in),
           HB_GATE_REFUSED_REGISTER);

    // The register outranks the image state, so the reason names the stronger fact.
    in = full();
    in.boot = HB_BOOT_REFUSED;
    expect("deauth with a disowned image", hb_gate_eval(HB_EFFECT_DEAUTH, &in),
           HB_GATE_REFUSED_REGISTER);
    expect("card write with a disowned image", hb_gate_eval(HB_EFFECT_CARD_WRITE, &in),
           HB_GATE_REFUSED_IMAGE);
    expect("scoped app with a disowned image", hb_gate_eval(HB_EFFECT_SCOPED_APP, &in),
           HB_GATE_REFUSED_IMAGE);

    // No scope, an unconfirmed scope, and a scope that was ended.
    in = full();
    in.scope_active = false;
    expect("no scope", hb_gate_eval(HB_EFFECT_IR_TX, &in), HB_GATE_REFUSED_SCOPE);
    in = full();
    in.scope_confirmed = false;
    expect("scope not confirmed", hb_gate_eval(HB_EFFECT_SCOPED_APP, &in), HB_GATE_REFUSED_SCOPE);
    expect("scope not confirmed, ir", hb_gate_eval(HB_EFFECT_IR_TX, &in), HB_GATE_REFUSED_SCOPE);

    // The capability bit is separate from the scope: a confirmed scope does not
    // grant transmitting.
    in = full();
    in.perms = HB_PERM_STORAGE_R | HB_PERM_STORAGE_W;
    expect("ir tx without HW_IR", hb_gate_eval(HB_EFFECT_IR_TX, &in), HB_GATE_REFUSED_PERM);
    expect("card write without HW_NFC", hb_gate_eval(HB_EFFECT_CARD_WRITE, &in), HB_GATE_REFUSED_PERM);
    expect("erase without SYS_ADMIN", hb_gate_eval(HB_EFFECT_ERASE, &in), HB_GATE_REFUSED_PERM);
    // An effect with no bit of its own still needs the scope.
    expect("scoped app without any bit", hb_gate_eval(HB_EFFECT_SCOPED_APP, &in), HB_GATE_ALLOW);

    // Missing or impossible inputs never pass.
    expect("no inputs", hb_gate_eval(HB_EFFECT_SCOPED_APP, NULL), HB_GATE_REFUSED_PERM);
    in = full();
    expect("effect out of range", hb_gate_eval(HB_EFFECT__COUNT, &in), HB_GATE_REFUSED_PERM);

    // A board flashed from source: no manifest, which is not a failure and must
    // not read as a pass either. It passes the image test and still needs a scope.
    in = full();
    in.boot = HB_BOOT_ABSENT;
    expect("source-flashed, card write, scope and bit granted",
           hb_gate_eval(HB_EFFECT_CARD_WRITE, &in), HB_GATE_ALLOW);
    in.scope_confirmed = false;
    expect("source-flashed, no confirmed scope", hb_gate_eval(HB_EFFECT_CARD_WRITE, &in),
           HB_GATE_REFUSED_SCOPE);

    // Every effect names a claim or says it has none, and every name is a word.
    for (unsigned e = 0; e < (unsigned)HB_EFFECT__COUNT; e++) {
        checks++;
        const char *n = hb_gate_effect_name((hb_effect_t)e);
        if (!n || !n[0] || strcmp(n, "?") == 0) { failures++; printf("FAIL effect %u has no name\n", e); }
        const char *cid = hb_gate_effect_claim((hb_effect_t)e);
        if (cid) {
            checks++;
            // Every effect that cites a row must cite one that exists. A gate
            // pointing at a row nobody can look up is a refusal with no reason.
            if (!hb_claim_by_id(cid)) { failures++; printf("FAIL effect %u cites %s, which is not a row\n", e, cid); }
        }
    }

    printf("gate: %d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
