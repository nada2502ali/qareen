// deps: ../../components/qareen/src/core/hb_baseline.c ../../components/qareen/src/core/hb_detect.c ../../components/qareen/src/core/hb_rsn.c ../../components/qareen/src/core/hb_effect.c ../../components/qareen/src/core/hb_log.c ../tests/stub_hal.c
// Q357: the baseline writer. Two things are measured here and they are different claims: that the change goes
// through the gate and a refusal stops it, and that the proof names the network and whether it was a mark or a
// forget - because that proof is the only control this effect has.
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include "hb_baseline.h"
#include "hb_detect.h"
#include "hb_gate.h"

static int s_pass, s_fail;
static void check(const char *what, bool ok)
{
    if (ok) s_pass++;
    else { s_fail++; printf("  FAIL %s\n", what); }
}

/* The gate is stubbed so the decision is the variable, not the device state: whether a token verifies is the
 * gate's own suite. This suite asks whether the writer asks the gate at all and what it does with the answer. */
static hb_gate_decision_t s_decision = HB_GATE_ALLOW;
static int s_calls;
static hb_effect_t s_effect;
static hb_authority_t s_authority;
hb_gate_decision_t hb_gate_check_target(hb_effect_t e, uint32_t ip_be, hb_authority_t auth)
{
    (void)ip_be;
    s_calls++; s_effect = e; s_authority = auth;
    return s_decision;
}

int main(void)
{
    const uint8_t bssid[6] = { 0x02, 0x11, 0x22, 0x33, 0x44, 0x55 };

    /* 1. Allowed: the change lands and the gate was asked for the baseline effect under a scope token. */
    s_decision = HB_GATE_ALLOW;
    const size_t before = hb_detect_baseline_count();
    check("an allowed mark returns HB_OK", hb_baseline_set("home", HB_CLASS_WPA2_PSK, bssid, false, "test") == HB_OK);
    check("the baseline grew by one", hb_detect_baseline_count() == before + 1);
    check("the writer asked the gate", s_calls == 1);
    check("for HB_EFFECT_BASELINE_SET", s_effect == HB_EFFECT_BASELINE_SET);
    check("under the scope token", s_authority == HB_AUTH_SCOPE_TOKEN);

    /* 2. Refused: the same call changes nothing and says why. This is the direction that matters - a writer that
     * records without asking is the defect Q353 closed was about, one field over. */
    s_decision = HB_GATE_REFUSED_SCOPE;
    const size_t held = hb_detect_baseline_count();
    check("a refused mark returns HB_ERR_PERM",
          hb_baseline_set("elsewhere", HB_CLASS_OPEN, bssid, false, "test") == HB_ERR_PERM);
    check("and the baseline is unchanged", hb_detect_baseline_count() == held);
    s_decision = HB_GATE_REFUSED_REGISTER;
    check("a refused class refuses too, and is not read as a scope refusal",
          hb_baseline_set("elsewhere", HB_CLASS_OPEN, bssid, false, "test") == HB_ERR_PERM);
    check("with the baseline still unchanged", hb_detect_baseline_count() == held);

    /* 3. The two forget directions. */
    s_decision = HB_GATE_ALLOW;
    check("forgetting a network that is not there is an argument error",
          hb_baseline_set("nosuchnet", HB_CLASS_OPEN, bssid, true, "test") == HB_ERR_ARG);
    check("forgetting one that is there succeeds",
          hb_baseline_set("home", HB_CLASS_WPA2_PSK, bssid, true, "test") == HB_OK);
    check("and the count is back to what it was", hb_detect_baseline_count() == before);

    /* 4. The proof: the only control this effect has, read directly. */
    {
        hb_effect_proof_t p;
        memset(&p, 0, sizeof p);
        const hb_baseline_change_t c = { .ssid = "home", .sec = HB_CLASS_WPA2_PSK, .bssid = bssid, .forget = false };
        check("the add body returns HB_OK", hb_baseline_body((void *)&c, &p) == HB_OK);
        check("the proof names the add", strcmp(p.kind, "baseline_add") == 0);
        check("the proof carries the SSID, the class and the BSSID",
              strstr(p.value, "home/WPA2-PSK/02:11:22:33:44:55") != NULL);

        const hb_baseline_change_t f = { .ssid = "home", .sec = HB_CLASS_WPA2_PSK, .bssid = bssid, .forget = true };
        check("the forget body returns HB_OK", hb_baseline_body((void *)&f, &p) == HB_OK);
        check("the proof names the forget, not the add", strcmp(p.kind, "baseline_forget") == 0);
        check("and carries the same network", strstr(p.value, "home/") != NULL);

        const hb_baseline_change_t missing = { .ssid = "nosuchnet", .sec = 0, .bssid = bssid, .forget = true };
        check("a forget of nothing returns HB_ERR_ARG", hb_baseline_body((void *)&missing, &p) == HB_ERR_ARG);
        check("and the proof says there was nothing to forget",
              strcmp(p.kind, "baseline_forget") == 0 && strcmp(p.value, "no such entry") == 0);
    }

    printf("test_baseline: %d checks, %d failures\n", s_pass + s_fail, s_fail);
    return s_fail ? 1 : 0;
}
