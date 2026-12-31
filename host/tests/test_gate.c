// deps: ../../components/qareen/src/core/hb_gate_record.c ../tests/stub_hal.c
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

/* Q591 closed: the card write's set is presence and the management token, so a fixture that offers a scope token
 * is asking it with the wrong authority. This gives an effect the authority its own row declares. */
static hb_gate_inputs_t offering(hb_gate_inputs_t in, hb_effect_t e)
{
    const uint32_t m = hb_gate_effect_authorities(e);
    if (m == 0) { in.authority = HB_AUTH_NONE; in.presence = true; }
    else if (m & HB_AUTH_PRESENCE) { in.authority = HB_AUTH_PRESENCE; in.presence = true; }
    return in;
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
    /* Q417: the fixture models an action on a named network target. The zero-target case is its own
     * row below rather than the default here. */
    in.target_named = true;
    return in;
}

/* Q417: what the scope governs, pinned. The scope claims network reach, so the gate has to know which
 * effects are network-bearing, and a network-bearing effect that names no target is refused with a
 * sentence the operator reads.
 *
 * The row that matters as much as the refusal is the last one: no network-bearing effect has a caller
 * today, so nothing on main reaches the target check. That is the honest state of this row, and it is
 * asserted rather than described, so the day a module that acts on a named host lands, this fires and
 * the target row has to be written with it. */
static void test_q417_zero_target(void)
{
    /* The local effects keep passing with no target, because their guard is the token or the PIN and a
     * CIDR cannot describe them. SCOPED_APP is here on purpose: it is a launch by id, not a reach. */
    {
        static const hb_effect_t local[] = {
            HB_EFFECT_SCOPED_APP, HB_EFFECT_CARD_WRITE, HB_EFFECT_IR_TX,
            HB_EFFECT_GPIO_DRIVE, HB_EFFECT_CONSOLE_WRITE, HB_EFFECT_BASELINE_SET,
        };
        for (unsigned i = 0; i < sizeof local / sizeof local[0]; i++) {
            hb_gate_inputs_t l = offering(full(), local[i]);
            l.target_named = false;
            /* Q589 closed: CONSOLE_WRITE and BASELINE_SET take presence, so the state in which their target
             * check is reached is the caller offering no token and a device with presence proved.
             * Without that they are refused at the authority stage and this row would be measuring
             * the wrong stage. */
            char what[96];
            snprintf(what, sizeof what, "Q417 %s with no target is not refused for the target",
                     hb_gate_effect_name(local[i]));
            expect(what, hb_gate_eval(local[i], &l), HB_GATE_ALLOW);
        }
    }

    /* The classification, by name, covering every effect: a new effect has to be classified on purpose
     * rather than defaulting into "local" one enum value at a time. */
    {
        static const struct { hb_effect_t e; bool network; } rows[] = {
            { HB_EFFECT_SCOPED_APP,   false },  // a launch by id (hb_app.c:87), no target to name
            { HB_EFFECT_RADIO_TX,     true  },  // transmits at something
            { HB_EFFECT_CARD_WRITE,   false },  // this device's card; the management token guards it
            { HB_EFFECT_IR_TX,        false },  // a frame at a TV in the room
            { HB_EFFECT_ERASE,        false },  // this device's storage
            { HB_EFFECT_DEAUTH,       true  },  // a class the register refuses
            { HB_EFFECT_JAM,          true  },  // a class the register refuses
            { HB_EFFECT_CRED_CAPTURE, true  },  // a class the register refuses
            { HB_EFFECT_FLOOD,        true  },  // a class the register refuses
            { HB_EFFECT_GPIO_DRIVE,   false },  // a pin on this board
            { HB_EFFECT_CONSOLE_WRITE,false },  // this device over its lead
            { HB_EFFECT_LOCK_SET,     false },  // this device's PIN
            { HB_EFFECT_BASELINE_SET, false },  // what this device will alert on
            { HB_EFFECT_RADIO_RX,     false },  // listening: the five acquiring apps, no target to name
            { HB_EFFECT_WIFI_JOIN,    false },  // an SSID or a BSSID: a CIDR cannot describe one
            { HB_EFFECT_WIFI_AP,      false },  // the network this device runs, named by its own settings
            { HB_EFFECT_CARD_READ,    false },  // a capture leaving this device's card; the management token guards it
            { HB_EFFECT_CARD_LIST,    false },  // the inventory of this device's card; the same token guards it
            { HB_EFFECT_NET_PROBE,    true  },  // a connect to a host on the joined network: it acts on something
        };
        const unsigned n = (unsigned)(sizeof rows / sizeof rows[0]);
        checks++;
        if (n != (unsigned)HB_EFFECT__COUNT) {
            failures++; printf("FAIL Q417 the classification does not cover all %u effects\n",
                               (unsigned)HB_EFFECT__COUNT);
        }
        for (unsigned i = 0; i < n; i++) {
            char what[96];
            snprintf(what, sizeof what, "Q417 %s is classified %s", hb_gate_effect_name(rows[i].e),
                     rows[i].network ? "network-bearing" : "local");
            checks++;
            if (hb_gate_effect_needs_target(rows[i].e) != rows[i].network) {
                failures++; printf("FAIL %s\n", what);
            }
        }
    }

    /* A refused class keeps its own reason: the register is read before the target, so deauth with no
     * target reads "the register refuses this", which is the stronger fact. */
    hb_gate_inputs_t deauth = full();
    deauth.target_named = false;
    expect("Q417 deauth with no target is still refused by the register",
           hb_gate_eval(HB_EFFECT_DEAUTH, &deauth), HB_GATE_REFUSED_REGISTER);

    /* a closed finding: the no-target refusal row is gone, because it was dead - every effect that needs a target
     * is refused by the register, and the register is read first. This is the coupling that replaces it:
     * if an effect the register allows ever needs a target, the gate would judge it against a scope with
     * nothing to judge, and the row has to come back with a test that reaches it. So this fails rather
     * than the dead row quietly becoming true. */
    {
        int unreachable = 0, network = 0;
        for (unsigned e = 0; e < (unsigned)HB_EFFECT__COUNT; e++) {
            const hb_effect_t eff = (hb_effect_t)e;
            if (!hb_gate_effect_needs_target(eff)) continue;
            network++;
            hb_gate_inputs_t t = full();
            t.target_named = false;
            if (hb_gate_eval(eff, &t) == HB_GATE_REFUSED_REGISTER) unreachable++;
            /* And no network-bearing effect accepts the management token, so the ordering of the
             * refusal against that allow has no subject through the real call site either. */
            checks++;
            if (hb_gate_effect_authorities(eff) & HB_AUTH_MANAGEMENT_TOKEN) {
                failures++; printf("FAIL Q417 %s is network-bearing and accepts the management token\n",
                                   hb_gate_effect_name(eff));
            }
        }
        checks++;
        if (network == 0) { failures++; printf("FAIL Q417 nothing is classified network-bearing\n"); }
        checks++;
        /* A5: HB_EFFECT_NET_PROBE is the first allowed effect that needs a target, so the no-target row now has a
         * subject through the real call site. The count of register-refused ones is allowed to be one short of the
         * total exactly when that shortfall is the probe, and the probe's own case is measured below - the row this
         * check was protecting against going dead now has a test that reaches it. */
        const int probe_needs_target = hb_gate_effect_needs_target(HB_EFFECT_NET_PROBE) ? 1 : 0;
        if (unreachable + probe_needs_target != network) {
            failures++;
            printf("FAIL a closed finding %d of %d effects that need a target are not register-refused and are not "
                   "the probe, so a target-less call can reach the gate and the no-target row has to come back with a "
                   "test that reaches it\n", network - unreachable - probe_needs_target, network);
        }
        checks++;
        {
            hb_gate_inputs_t t = full();
            t.target_named = false;
            if (hb_gate_eval(HB_EFFECT_NET_PROBE, &t) == HB_GATE_ALLOW) {
                failures++; printf("FAIL a probe with no target was allowed: the target is the joined subnet, and "
                                   "a probe that names none is the one call this row exists to refuse\n");
            }
        }
    }
}

/* Q654 closed: every authority is one bit, and no two share a bit. The gate intersects an authority with an
 * effect's row, so a value with extra bits set still intersects and still allows - which is why the
 * mutation run found HB_AUTH_MANAGEMENT_TOKEN = -1u << 1 surviving every vector above. Nothing here
 * asked what the constants are, only what the gate decided. */
static void test_authority_is_one_bit(void)
{
    const struct { const char *name; uint32_t v; } a[] = {
        { "management_token", HB_AUTH_MANAGEMENT_TOKEN },
        { "passive",          HB_AUTH_PASSIVE },
        { "presence",         HB_AUTH_PRESENCE },
    };
    uint32_t seen = 0;
    for (size_t i = 0; i < sizeof a / sizeof a[0]; i++) {
        checks++;
        if (a[i].v == 0 || (a[i].v & (a[i].v - 1)) != 0) {
            failures++;
            printf("FAIL authority %s is not a single bit: 0x%08x\n", a[i].name, (unsigned)a[i].v);
        }
        if (a[i].v & seen) {
            failures++;
            printf("FAIL authority %s shares a bit with another authority: 0x%08x\n",
                   a[i].name, (unsigned)a[i].v);
        }
        seen |= a[i].v;
    }
}

int main(void)
{
    test_q417_zero_target();
    test_authority_is_one_bit();
    hb_gate_inputs_t in = full();
    expect("scoped app, everything granted", hb_gate_eval(HB_EFFECT_SCOPED_APP, &in), HB_GATE_ALLOW);
    // Sub-GHz transmit is a refused row now, so the gate refuses it on a fully
    // authorised device. This vector is the reason the register check comes
    // first; if it ever passes, the ordering has moved.
    expect("radio tx, everything granted", hb_gate_eval(HB_EFFECT_RADIO_TX, &in),
           HB_GATE_REFUSED_REGISTER);
    {
        hb_gate_inputs_t c = offering(in, HB_EFFECT_CARD_WRITE);
        expect("card write, everything granted", hb_gate_eval(HB_EFFECT_CARD_WRITE, &c), HB_GATE_ALLOW);
    }
    /* The defect this change fixes, as a vector. A join and the access point both asked the gate as
     * HB_EFFECT_RADIO_TX, which maps to C13, and C13 refuses unconditionally - so on a fully authorised
     * device both were refused by the register, Join and the file-transfer page were dead, and the page
     * told the operator to install a token that cannot change a register refusal. These two assertions
     * are the red direction: they fail on the tree before this commit. */
    {
        hb_gate_inputs_t j = offering(in, HB_EFFECT_WIFI_JOIN);
        expect("wifi join, everything granted", hb_gate_eval(HB_EFFECT_WIFI_JOIN, &j), HB_GATE_ALLOW);
        hb_gate_inputs_t a = offering(in, HB_EFFECT_WIFI_AP);
        expect("wifi access point, everything granted", hb_gate_eval(HB_EFFECT_WIFI_AP, &a), HB_GATE_ALLOW);
    }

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
    /* Q591 closed: the card write takes presence, so the fixture offers presence to reach the capability stage. */
    {
        hb_gate_inputs_t c = offering(in, HB_EFFECT_CARD_WRITE);
        expect("card write without HW_NFC", hb_gate_eval(HB_EFFECT_CARD_WRITE, &c), HB_GATE_REFUSED_PERM);
    }
    expect("erase without SYS_ADMIN", hb_gate_eval(HB_EFFECT_ERASE, &in), HB_GATE_REFUSED_PERM);
    // An effect with no bit of its own still needs the scope.
    expect("scoped app without any bit", hb_gate_eval(HB_EFFECT_SCOPED_APP, &in), HB_GATE_ALLOW);

    // Missing or impossible inputs never pass.
    /* Item 18 of the 18 Dec audit: these two are programming errors, not permissions, and the permission sentence
     * sends an operator to a screen that cannot fix either. */
    expect("no inputs", hb_gate_eval(HB_EFFECT_SCOPED_APP, NULL), HB_GATE_REFUSED_PROGRAM);
    in = full();
    expect("effect out of range", hb_gate_eval(HB_EFFECT__COUNT, &in), HB_GATE_REFUSED_PROGRAM);

    // A board flashed from source has no manifest. Q732: an absent manifest is refused on the same line as a
    // manifest that could not be read - "there is nothing to check" is not safer than "I could not check it", and
    // the gate used to rank the unknown as the safe side. This assertion used to expect HB_GATE_ALLOW: the suite
    // had encoded the defect, and now it encodes the fix. The old expectation was the hole written down as a
    // requirement, and the row that records it is Q732.
    in = offering(full(), HB_EFFECT_CARD_WRITE);
    in.boot = HB_BOOT_ABSENT;
    expect("source-flashed, card write, presence and bit granted, Q732 refuses",
           hb_gate_eval(HB_EFFECT_CARD_WRITE, &in), HB_GATE_REFUSED_IMAGE_UNVERIFIED);
    /* The scope rule is measured on an effect that takes a scope: presence is a complete answer where an effect
     * declares it, so the card write cannot show this stage any more (Q591 closed). */
    in = full();
    in.boot = HB_BOOT_ABSENT;
    in.scope_confirmed = false;
    /* Q732 again, and it shows the order of the stages: the image is asked first, so an absent manifest now
     * answers here before the scope rule is reached. The refusal is the same one as the case above, and the scope
     * rule is measured on a board whose image did verify. */
    expect("source-flashed, no confirmed scope, Q732 refuses at the image",
           hb_gate_eval(HB_EFFECT_SCOPED_APP, &in), HB_GATE_REFUSED_IMAGE_UNVERIFIED);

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
            HB_GATE_REFUSED_AUTHORITY, HB_GATE_REFUSED_UNRECORDED,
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
    /* The console carries no capability bit on purpose: it is presence-only, and the gate allows it on a
     * proved presence before the bits are read (hb_gate_presence_only). A bit here would be a permission
     * nothing asks for, which is what HB_PERM_SYS_ADMIN was until this assertion replaced it. */
    if (hb_gate_effect_perm(HB_EFFECT_CONSOLE_WRITE) != 0) {
        failures++; printf("FAIL console write asks for a capability bit\n");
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

    // Q223/Q185 closed: free_kb -1 means "the card could not be measured", and it is the only value that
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
        f.boot = "verified"; f.free_kb = lost; f.target = ""; f.token = "none";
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
        checks++;
        if (!strstr(rec, "\"lock_set\":true")) {
            failures++; printf("FAIL the record has no lock_set field: %s\n", n ? rec : "(no record)");
        }
        checks++;
        if (strstr(rec, "pin_set")) {
            failures++; printf("FAIL the record still carries pin_set: %s\n", n ? rec : "(no record)");
        }

        // Q185 closed: the worst case fits the buffer the device uses. Every field at the width the record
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

    /* Item 11 rule 2: an effect the product refuses by decision is refused for every authority, not only
     * for the one a test happened to present. RADIO_TX and IR_TX are refused because the register names them
     * (C13 refused) and the four action classes because the register refuses them. The list is here rather than
     * derived because a name leaving it is a decision, and a decision should show up in a diff. What the check
     * adds is the second axis: the class path refuses before any authority is read, so no authority may reach an
     * ALLOW - including HB_AUTH_PASSIVE, which is the one class that allows an effect on a device with no scope.
     *
     * IR_TX and ERASE are not in this list, and that is the register being right rather than a gap. A stub is
     * something the product intends to do and has not built: infrared has an application page, and erasing is an
     * operation the device will need. A test that forbade either from ever being ALLOWED would forbid the feature
     * it is protecting, and it would go red for the wrong reason the day somebody implements one. What the row
     * asks of a stub is the question below and above, not this one: the call site consults the gate, the effect
     * is named, and with no authority it is refused - which the loop over every effect already asserts. What
     * stops an infrared transmit or an erase on this device today is that nothing implements either, not the
     * gate, and that is the sentence the review keeps. */
    {
        const hb_effect_t refused[] = {
            HB_EFFECT_RADIO_TX,
            HB_EFFECT_DEAUTH, HB_EFFECT_JAM, HB_EFFECT_CRED_CAPTURE, HB_EFFECT_FLOOD,
        };
        const hb_authority_t authorities[] = {
            HB_AUTH_NONE, HB_AUTH_SCOPE_TOKEN, HB_AUTH_MANAGEMENT_TOKEN, HB_AUTH_PASSIVE,
        };
        for (unsigned i = 0; i < sizeof refused / sizeof refused[0]; i++) {
            for (unsigned a = 0; a < sizeof authorities / sizeof authorities[0]; a++) {
                hb_gate_inputs_t t = full();
                t.authority = authorities[a];
                checks++;
                if (hb_gate_eval(refused[i], &t) == HB_GATE_ALLOW) {
                    failures++;
                    printf("FAIL %s allowed under authority %u\n", hb_gate_effect_name(refused[i]),
                           (unsigned)authorities[a]);
                }
            }
        }
    }

    printf("gate: %d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
