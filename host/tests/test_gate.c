// deps: ../../components/qareen/src/core/hb_gate_record.c ../tests/stub_hal.c
// caps: C01 — this suite names the claim it proves the logic of.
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
    in.authority = HB_AUTH_SCOPE_TOKEN;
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

    // A manifest the device cannot check is refused with its own word: the evidence
    // record stores the decision, and telling a record that the manifest disowned an
    // image the device simply could not read is a false sentence in evidence (Q100).
    in = full();
    in.boot = HB_BOOT_UNVERIFIABLE;
    expect("card write with an uncheckable manifest", hb_gate_eval(HB_EFFECT_CARD_WRITE, &in),
           HB_GATE_REFUSED_IMAGE_UNVERIFIED);
    checks++;
    if (strstr(hb_gate_decision_name(HB_GATE_REFUSED_IMAGE_UNVERIFIED), "disowns")) {
        failures++;
        printf("FAIL the uncheckable-manifest verdict still says the manifest disowned it\n");
    }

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

    // The numeric contract, and the two holes mutation found. HB_GATE_ALLOW is 0
    // because a verdict is written to the record and read back as a value: a mutant
    // that renumbers the enum changes what an old record means, and this suite
    // passed four of those (ALLOW = 1, -1, 0+1, 0-1) until this pin existed.
    {
        static const hb_gate_decision_t all[] = {
            HB_GATE_ALLOW, HB_GATE_REFUSED_REGISTER, HB_GATE_REFUSED_IMAGE,
            HB_GATE_REFUSED_IMAGE_UNVERIFIED,
            HB_GATE_REFUSED_SCOPE, HB_GATE_REFUSED_TOKEN, HB_GATE_REFUSED_PERM,
        };
        const unsigned n = (unsigned)(sizeof all / sizeof all[0]);
        checks++;
        if (HB_GATE_ALLOW != 0) { failures++; printf("FAIL HB_GATE_ALLOW is %d, not 0\n", (int)HB_GATE_ALLOW); }
        for (unsigned a = 0; a < n; a++) {
            checks++;
            if (!hb_gate_decision_name(all[a])[0]) { failures++; printf("FAIL verdict %u has no name\n", a); }
            for (unsigned b = a + 1; b < n; b++) {
                checks++;
                if (all[a] == all[b]) { failures++; printf("FAIL verdicts %u and %u share a value\n", a, b); }
            }
            if (a) {
                // A refusal is never zero, so code that tests a verdict for truth
                // cannot read a refusal as a pass.
                checks++;
                if (all[a] == 0) { failures++; printf("FAIL refusal %u is 0\n", a); }
            }
        }
    }

    // A valid token that does not cover the effect: everything else granted, and no
    // effect may be allowed. Mutation showed the suite never asked this.
    for (unsigned e = 0; e < (unsigned)HB_EFFECT__COUNT; e++) {
        hb_gate_inputs_t t = full();
        t.token_covers = false;
        checks++;
        if (hb_gate_eval((hb_effect_t)e, &t) == HB_GATE_ALLOW) {
            failures++; printf("FAIL effect %u allowed without a covering token\n", e);
        }
    }

    // The permission table ends in `default: return 0`, so an effect that lost its
    // row would ask for nothing and be allowed to anyone holding a scope. Pin the
    // administrative rows by name, and pin that an effect asking for no bit is never
    // refused FOR a bit.
    checks++;
    if (hb_gate_effect_perm(HB_EFFECT_CONSOLE_WRITE) != HB_PERM_SYS_ADMIN) {
        failures++; printf("FAIL console write does not ask for SYS_ADMIN\n");
    }
    checks++;
    if (hb_gate_effect_perm(HB_EFFECT_LOCK_SET) != HB_PERM_HW_GPIO) {
        failures++; printf("FAIL lock set does not ask for HW_GPIO\n");
    }
    for (unsigned e = 0; e < (unsigned)HB_EFFECT__COUNT; e++) {
        hb_gate_inputs_t t = full();
        t.perms = 0;
        const hb_gate_decision_t got = hb_gate_eval((hb_effect_t)e, &t);
        const uint32_t need = hb_gate_effect_perm((hb_effect_t)e);
        checks++;
        if (need && got == HB_GATE_ALLOW) {
            failures++; printf("FAIL effect %u allowed with no capability\n", e);
        }
        checks++;
        if (!need && got == HB_GATE_REFUSED_PERM) {
            failures++; printf("FAIL effect %u asks for no capability yet is refused for one\n", e);
        }
    }

    // Q223/Q185: free_kb -1 means "the card could not be measured", and it is the only value that
    // says the device could not read the card. The stub returned HB_OK in every suite, so this
    // branch was dead where it could be checked and every record carried the same number.
    {
        extern void stub_storage_usage_rc(hb_result_t);
        extern void stub_storage_set(bool, uint32_t, uint32_t);
        stub_storage_set(true, 1300000, 3900000);
        stub_storage_usage_rc(HB_OK);
        checks++;
        if (hb_gate_free_kb() != 2600000) {
            failures++; printf("FAIL measured card: free_kb %d, want 2600000\n", (int)hb_gate_free_kb());
        }
        stub_storage_usage_rc(HB_ERR);
        const int32_t lost = hb_gate_free_kb();
        checks++;
        if (lost != -1) { failures++; printf("FAIL unmeasurable card: free_kb %d, want -1\n", (int)lost); }

        // And the record says so: a record that says 0 free KB when nothing was measured accuses the
        // operator's card of being full.
        hb_gate_record_fields_t f;
        memset(&f, 0, sizeof f);
        f.effect_key = "card_write"; f.effect_name = "Card write"; f.decision = "allow";
        f.boot = "verified"; f.free_kb = lost; f.target = ""; f.target_desc = "nec addr=0x0020 cmd=0x10 repeats=1"; f.token = "none";
        f.operator_name = "none"; f.scope = "none"; f.case_id = "none"; f.mode = "token";
        f.clock = "stub"; f.time_unix = 1765000000; f.monotonic_ms = 1; f.boot_id = 0xabc;
        f.lock_set = true;
        char rec[HB_GATE_REC_CAP];
        const size_t n = hb_gate_record_build(rec, sizeof rec, &f);
        checks++;
        if (!n || !strstr(rec, "\"free_kb\":-1")) {
            failures++; printf("FAIL free_kb -1 not in the record: %s\n", n ? rec : "(no record)");
        }

        // Q310: the record says which shape it is, and the field is named for what it records. A
        // reader of a card two years from now has to be able to tell schema 1's `pin_set` (which
        // claimed authentication stood in front) from schema 2's `lock_set` (a PIN value exists).
        checks++;
        if (!strstr(rec, "\"schema\":2")) {
            failures++; printf("FAIL the record does not say schema 2: %s\n", n ? rec : "(no record)");
        }
        // "C15": the authorisation record carries the IR target it authorised.
        checks++;
        if (!strstr(rec, "\"target_desc\":\"nec addr=0x0020 cmd=0x10 repeats=1\"")) {
            failures++; printf("FAIL C15 target_desc not bound in authorisation record: %s\n", rec);
        }
        checks++;
        if (!strstr(rec, "\"lock_set\":true")) {
            failures++; printf("FAIL the record has no lock_set field: %s\n", n ? rec : "(no record)");
        }
        checks++;
        if (strstr(rec, "pin_set")) {
            failures++; printf("FAIL the record still carries pin_set: %s\n", n ? rec : "(no record)");
        }

        // Q185: the worst case fits the buffer the device uses. Every field at the width the record
        // can carry; a field that grows past the buffer fails the compile-time assert first, and this
        // fails the suite if that assert is ever loosened.
        char wide_token[17], wide_op[25], wide_cidr[20], wide_case[17];
        memset(wide_token, 't', sizeof wide_token - 1); wide_token[16] = 0;
        memset(wide_op, 'o', sizeof wide_op - 1); wide_op[24] = 0;
        memset(wide_cidr, '1', sizeof wide_cidr - 1); wide_cidr[19] = 0;
        memset(wide_case, 'c', sizeof wide_case - 1); wide_case[16] = 0;
        f.token = wide_token; f.operator_name = wide_op; f.scope = wide_cidr; f.case_id = wide_case;
        f.target = "255.255.255.255"; f.free_kb = -2147483647 - 1;
        f.time_unix = 9223372036854775807L; f.monotonic_ms = 18446744073709551615ULL;
        f.boot_id = 0xffffffffUL;
        checks++;
        const size_t wn = hb_gate_record_build(rec, sizeof rec, &f);
        if (wn == 0 || wn >= HB_GATE_REC_CAP) {
            failures++; printf("FAIL worst-case record is %zu of %d bytes\n", wn, HB_GATE_REC_CAP);
        }
        // A buffer too small must refuse rather than truncate: the record is evidence, and half a
        // record that parses is worse than none.
        checks++;
        if (hb_gate_record_build(rec, 8, &f) != 0) {
            failures++; printf("FAIL a record too large for its buffer was not refused\n");
        }
        stub_storage_usage_rc(HB_OK);
        stub_storage_set(true, 1300000, 3900000);
    }

    printf("gate: %d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
