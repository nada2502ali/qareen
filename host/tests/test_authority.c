// deps: ../../components/qareen/src/core/hb_gate_record.c ../tests/stub_hal.c
/* Q353 closed: the authority check has to be shown to refuse, not shown not to get in the way. Every fixture in
 * test_gate.c now carries a valid scope token, which is right for those vectors and means none of them can
 * tell whether the authority input does anything - the fill_proof failure one field over. These checks offer
 * the wrong authority on purpose.
 *
 * Note on the register: RADIO_TX declares scope_token AND answers to claim C13, which the register refuses.
 * Offering it any authority at all therefore reaches REFUSED_REGISTER, not REFUSED_AUTHORITY - the ordering
 * the check is placed to preserve. That is measured here rather than assumed, and the authority refusal is
 * measured on effects the register does not refuse. */
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include "hb_gate.h"

static int s_pass, s_fail;
static void check(const char *what, bool ok)
{
    if (ok) s_pass++;
    else { s_fail++; printf("  FAIL %s\n", what); }
}

/* An otherwise fully authorised device: verified image, confirmed scope, covering token, every capability. */
static hb_gate_inputs_t full(hb_authority_t a)
{
    hb_gate_inputs_t in;
    memset(&in, 0, sizeof in);
    in.boot = HB_BOOT_VERIFIED;
    in.scope_active = true;
    in.scope_confirmed = true;
    in.token_covers = true;
    in.perms = 0xffffffffu;
    in.authority = a;
    /* Q417: the fixture models an action on a named network target, which is what a scoped app does.
     * The zero-target case is its own row below rather than the default here. */
    in.target_named = true;
    return in;
}

static hb_gate_decision_t eval(hb_effect_t e, hb_authority_t a)
{
    hb_gate_inputs_t in = full(a);
    return hb_gate_eval(e, &in);
}

int main(void)
{
    /* 1. A refused class refuses whatever authority is offered: the ordering is a claim, so it is measured. */
    check("a refused class (DEAUTH, no authority row) refuses a valid scope token",
          eval(HB_EFFECT_DEAUTH, HB_AUTH_SCOPE_TOKEN) == HB_GATE_REFUSED_REGISTER);
    check("a refused class (JAM) refuses the management token",
          eval(HB_EFFECT_JAM, HB_AUTH_MANAGEMENT_TOKEN) == HB_GATE_REFUSED_REGISTER);
    check("a refused class (RADIO_TX) refuses the very authority it declares",
          eval(HB_EFFECT_RADIO_TX, HB_AUTH_SCOPE_TOKEN) == HB_GATE_REFUSED_REGISTER);
    check("a refused class (RADIO_TX) refuses no authority at all",
          eval(HB_EFFECT_RADIO_TX, HB_AUTH_NONE) == HB_GATE_REFUSED_REGISTER);

    /* 2. The wrong kind of authority, both directions the table has. No effect declares management_token
     * alone today, so the scope-only direction is measured from the other side: management offered where
     * only a scope token is accepted. */
    check("management_token offered to a scope-only effect is refused as an authority",
          eval(HB_EFFECT_SCOPED_APP, HB_AUTH_MANAGEMENT_TOKEN) == HB_GATE_REFUSED_AUTHORITY);
    check("management_token offered to the console write is refused as an authority",
          eval(HB_EFFECT_CONSOLE_WRITE, HB_AUTH_MANAGEMENT_TOKEN) == HB_GATE_REFUSED_AUTHORITY);
    /* Q888: the mirror now has a subject. HB_EFFECT_CARD_READ is the first effect that accepts the management token
     * alone - a capture leaving the card is approved by the credential the transfer page presents and by nothing
     * else - so the direction this block was waiting for is measured instead of asserted absent, and the count is
     * kept so a second one arrives with a failure rather than quietly. */
    {
        int mgmt_only = 0;
        for (unsigned e = 0; e < (unsigned)HB_EFFECT__COUNT; e++)
            if (hb_gate_effect_authorities((hb_effect_t)e) == HB_AUTH_MANAGEMENT_TOKEN) mgmt_only++;
        check("exactly two effects declare management_token alone: the card read and the card listing",
              mgmt_only == 2);
        check("the management token alone is accepted where it is declared",
              eval(HB_EFFECT_CARD_READ, HB_AUTH_MANAGEMENT_TOKEN) == HB_GATE_ALLOW);
        check("the management token alone is accepted on the card listing too",
              eval(HB_EFFECT_CARD_LIST, HB_AUTH_MANAGEMENT_TOKEN) == HB_GATE_ALLOW);
        check("a scope token is refused on the card read, whose set is the management token",
              eval(HB_EFFECT_CARD_READ, HB_AUTH_SCOPE_TOKEN) == HB_GATE_REFUSED_AUTHORITY);
        check("a scope token is refused on the card listing, whose set is the management token",
              eval(HB_EFFECT_CARD_LIST, HB_AUTH_SCOPE_TOKEN) == HB_GATE_REFUSED_AUTHORITY);
        check("no authority offered to the card read is refused as an authority",
              eval(HB_EFFECT_CARD_READ, HB_AUTH_NONE) == HB_GATE_REFUSED_AUTHORITY);
        check("no authority offered to the card listing is refused as an authority",
              eval(HB_EFFECT_CARD_LIST, HB_AUTH_NONE) == HB_GATE_REFUSED_AUTHORITY);
    }

    /* 3. No authority at all refuses wherever one is declared, and never falls through to the scope. */
    check("no authority offered to a scope-only effect is refused as an authority",
          eval(HB_EFFECT_SCOPED_APP, HB_AUTH_NONE) == HB_GATE_REFUSED_AUTHORITY);
    check("no authority offered to the card write is refused as an authority",
          eval(HB_EFFECT_CARD_WRITE, HB_AUTH_NONE) == HB_GATE_REFUSED_AUTHORITY);

    /* 4. And the accepted authorities still allow, so the check is not simply refusing everything. */
    check("a scope token is accepted where it is declared",
          eval(HB_EFFECT_SCOPED_APP, HB_AUTH_SCOPE_TOKEN) == HB_GATE_ALLOW);
    check("the management token is accepted on the card write",
          eval(HB_EFFECT_CARD_WRITE, HB_AUTH_MANAGEMENT_TOKEN) == HB_GATE_ALLOW);
    /* Q591 closed: the card write's set is presence and the management token (D140). An engagement's token no
     * longer reaches it, and this fires if it is ever put back without the decision being reopened. */
    check("the scope token is refused on the card write, whose set is presence and the management token",
          eval(HB_EFFECT_CARD_WRITE, HB_AUTH_SCOPE_TOKEN) == HB_GATE_REFUSED_AUTHORITY);

    /* 5. The authority refusal is a distinct fact from "no scope": with no scope and the wrong authority,
     * the authority is what the record says. */
    {
        hb_gate_inputs_t in = full(HB_AUTH_MANAGEMENT_TOKEN);
        in.scope_active = false;
        in.scope_confirmed = false;
        check("the wrong authority is refused before the scope, not reported as a scope refusal",
              hb_gate_eval(HB_EFFECT_SCOPED_APP, &in) == HB_GATE_REFUSED_AUTHORITY);
    }


    /* 6. The reason the card write declares two authorities: the management token has to work with no
     * scope at all, because the inbox is where a signed token arrives. Measured, not assumed - this is
     * the case the web path relies on and the one the scope checks would otherwise refuse. */
    {
        hb_gate_inputs_t in = full(HB_AUTH_MANAGEMENT_TOKEN);
        in.scope_active = false;
        in.scope_confirmed = false;
        in.token_covers = false;
        in.perms = 0;
        check("the management token allows the card write with no scope, no token and no capability bits",
              hb_gate_eval(HB_EFFECT_CARD_WRITE, &in) == HB_GATE_ALLOW);
        in.authority = HB_AUTH_SCOPE_TOKEN;
        check("the same inputs with a scope token are refused as the wrong authority for this effect",
              hb_gate_eval(HB_EFFECT_CARD_WRITE, &in) == HB_GATE_REFUSED_AUTHORITY);
    }
    /* 6b. Q591 closed: presence is the card write's other authority, and it is two facts rather than one -
     * proved presence allows the press, a claim with nothing proved is refused. One plant per authority, so
     * neither branch of the disjunction is assumed. */
    {
        hb_gate_inputs_t in = full(HB_AUTH_PRESENCE);
        in.presence = true;
        check("presence proved allows the card write with no scope, no token and no capability bits",
              hb_gate_eval(HB_EFFECT_CARD_WRITE, &in) == HB_GATE_ALLOW);
        in.presence = false;
        check("presence claimed with nothing proved is refused as an authority, not believed",
              hb_gate_eval(HB_EFFECT_CARD_WRITE, &in) == HB_GATE_REFUSED_AUTHORITY);
        /* The token branch again, with no presence: the web path's case, where a browser cannot prove presence. */
        in = full(HB_AUTH_MANAGEMENT_TOKEN);
        in.presence = false;
        check("the management token allows the card write with no presence, which is the web path's case",
              hb_gate_eval(HB_EFFECT_CARD_WRITE, &in) == HB_GATE_ALLOW);
        check("the record can tell the two apart, so a disjunction does not disappear into a yes",
              strcmp(hb_gate_authority_name(HB_AUTH_PRESENCE),
                     hb_gate_authority_name(HB_AUTH_MANAGEMENT_TOKEN)) != 0);
        check("every effect that accepts more than one authority declares them by name, not by a default",
              hb_gate_effect_authorities(HB_EFFECT_CARD_WRITE)
                  == (uint32_t)(HB_AUTH_PRESENCE | HB_AUTH_MANAGEMENT_TOKEN));
    }

    /* 7. The record names the authority, so the chain can answer which of the two allowed an action. */
    {
        char rec[HB_GATE_REC_CAP];
        const hb_gate_record_fields_t f = {
            .effect_key = hb_gate_effect_key(HB_EFFECT_CARD_WRITE),
            .effect_name = hb_gate_effect_name(HB_EFFECT_CARD_WRITE),
            .decision = hb_gate_decision_name(HB_GATE_ALLOW),
            .authority = hb_gate_authority_name(HB_AUTH_MANAGEMENT_TOKEN),
            .boot = "verified", .target = "", .token = "none", .operator_name = "none",
            .scope = "none", .case_id = "none", .mode = "single", .clock = "boot",
        };
        const size_t n = hb_gate_record_build(rec, sizeof rec, &f);
        check("the authorisation record is built", n > 0);
        check("the authorisation record names the authority",
              n > 0 && strstr(rec, "\"authority\":\"management_token\"") != NULL);
        check("the authority field is a machine key, not the display name",
              n > 0 && strstr(rec, "management token") == NULL);
    }

    /* 8. Q447: passive radio use has a class of its own, and the gate - not the interface that takes the
     * radio - decides it. On the tree before this, the same empty device answered "this effect does not
     * accept that authority" for the class and "no valid scope token" for the one it declared, which is
     * why hb_radio.c skipped the gate for a receive and wrote the record itself. */
    {
        hb_gate_inputs_t in = full(HB_AUTH_PASSIVE);
        in.scope_active = false;
        in.scope_confirmed = false;
        in.token_covers = false;
        in.perms = 0;
        in.target_named = false;   /* listening names no target, and must not be refused for that */
        check("passive radio is allowed with no scope, no token, no capability and no target",
              hb_gate_eval(HB_EFFECT_RADIO_RX, &in) == HB_GATE_ALLOW);
        check("the class that allowed it is named passive in the record's vocabulary",
              strcmp(hb_gate_authority_name(HB_AUTH_PASSIVE), "passive") == 0);

        /* The other direction, on the same empty device: the effects that act are still refused. */
        in.authority = HB_AUTH_SCOPE_TOKEN;
        check("the same empty device is still refused a scoped app",
              hb_gate_eval(HB_EFFECT_SCOPED_APP, &in) == HB_GATE_REFUSED_SCOPE);
        /* Q591 closed: the card write takes presence, so a scope token is refused as the wrong authority. */
        check("and is still refused the card write",
              hb_gate_eval(HB_EFFECT_CARD_WRITE, &in) == HB_GATE_REFUSED_AUTHORITY);

        /* The class is not a skeleton key: it is accepted only where it is declared. */
        in.authority = HB_AUTH_PASSIVE;
        check("the passive class is refused on a scoped app",
              hb_gate_eval(HB_EFFECT_SCOPED_APP, &in) == HB_GATE_REFUSED_AUTHORITY);
        check("the passive class is refused on the console write",
              hb_gate_eval(HB_EFFECT_CONSOLE_WRITE, &in) == HB_GATE_REFUSED_AUTHORITY);

        /* A scope token is no longer an authority a receive accepts: the class is the answer for every
         * caller, so an app cannot arrive at a second answer by presenting something else. */
        check("a scope token offered to the receive is refused as the wrong authority",
              eval(HB_EFFECT_RADIO_RX, HB_AUTH_SCOPE_TOKEN) == HB_GATE_REFUSED_AUTHORITY);
        check("no authority offered to the receive is refused as an authority",
              eval(HB_EFFECT_RADIO_RX, HB_AUTH_NONE) == HB_GATE_REFUSED_AUTHORITY);

        /* The passive allow does not walk past the checks above it in hb_gate_eval. */
        in.authority = HB_AUTH_PASSIVE;
        in.boot = HB_BOOT_REFUSED;
        check("a disowned image still refuses passive radio",
              hb_gate_eval(HB_EFFECT_RADIO_RX, &in) == HB_GATE_REFUSED_IMAGE);
        in.boot = HB_BOOT_VERIFIED;
        check("the register still refuses a refused class offered the passive class",
              hb_gate_eval(HB_EFFECT_DEAUTH, &in) == HB_GATE_REFUSED_REGISTER);

        /* Exactly one effect declares it, so a second one cannot appear quietly. */
        {
            int passive = 0;
            for (unsigned e = 0; e < (unsigned)HB_EFFECT__COUNT; e++)
                if (hb_gate_effect_authorities((hb_effect_t)e) == HB_AUTH_PASSIVE) passive++;
            check("exactly one effect declares the passive class", passive == 1);
            check("and it is the receive",
                  hb_gate_effect_authorities(HB_EFFECT_RADIO_RX) == HB_AUTH_PASSIVE);
        }
    }

    printf("test_authority: %d checks, %d failures\n", s_pass + s_fail, s_fail);
    return s_fail ? 1 : 0;
}
