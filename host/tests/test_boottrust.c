// deps: (none: the boot-state mapping and the gate are header-only logic)
// Q91: "I cannot check this" and "I checked and it is wrong" must not be the same
// state. The verify result already distinguishes them; this pins the mapping and
// proves the gate treats an unverifiable image the same way it treats a refused one
// (nothing gated runs) without the two reading the same to a person.
#include <stdio.h>
#include <string.h>
#include "hb_crypto.h"
#include "hb_boottrust.h"
#include "hb_gate.h"

static int s_pass, s_fail;
static void check(const char *what, bool ok)
{
    if (ok) s_pass++;
    else { s_fail++; printf("  FAIL %s\n", what); }
}

int main(void)
{
    // ---- the mapping
    check("a good signature is verified", hb_boot_state_for_verify(HB_OK) == HB_BOOT_VERIFIED);
    check("a missing key is unverifiable",
          hb_boot_state_for_verify(HB_ERR_MANIFEST_KEY) == HB_BOOT_UNVERIFIABLE);
    check("a missing key is not a refusal",
          hb_boot_state_for_verify(HB_ERR_MANIFEST_KEY) != HB_BOOT_REFUSED);
    check("a bad signature is refused",
          hb_boot_state_for_verify(HB_ERR_IMAGE_HASH) == HB_BOOT_REFUSED);
    check("a broken chain is refused",
          hb_boot_state_for_verify(HB_ERR_CHAIN_BROKEN) == HB_BOOT_REFUSED);
    check("unverifiable is distinct from absent", HB_BOOT_UNVERIFIABLE != HB_BOOT_ABSENT);
    check("unverifiable is distinct from the not-yet-run state",
          HB_BOOT_UNVERIFIABLE != HB_BOOT_UNCHECKED);

    // ---- the gate: an image this device cannot check runs nothing, and the same
    // refusal class applies whether it was checked and found wrong or never checked
    int mismatch = 0, allowed = 0, unv_allow = 0;
    for (unsigned e = 0; e < (unsigned)HB_EFFECT__COUNT; e++) {
        hb_gate_inputs_t refused = { 0 };
        refused.boot = HB_BOOT_REFUSED;
        hb_gate_inputs_t unv = { 0 };
        unv.boot = HB_BOOT_UNVERIFIABLE;
        const hb_gate_decision_t d_ref = hb_gate_eval((hb_effect_t)e, &refused);
        const hb_gate_decision_t d_unv = hb_gate_eval((hb_effect_t)e, &unv);
        if (d_ref == HB_GATE_ALLOW) allowed++;
        if (d_unv == HB_GATE_ALLOW) unv_allow++;
        if (d_ref != d_unv) mismatch++;
    }
    check("a refused image allows no effect", allowed == 0);
    check("an unverifiable image allows no effect", unv_allow == 0);
    check("both image states give the same decision for every effect", mismatch == 0);

    // ---- and an absent manifest is still not an image refusal: a board flashed
    // from source keeps working, subject to scope and permission
    int absent_image_refusals = 0;
    for (unsigned e = 0; e < (unsigned)HB_EFFECT__COUNT; e++) {
        hb_gate_inputs_t absent = { 0 };
        absent.boot = HB_BOOT_ABSENT;
        if (hb_gate_eval((hb_effect_t)e, &absent) == HB_GATE_REFUSED_IMAGE) absent_image_refusals++;
    }
    check("an absent manifest is not an image refusal", absent_image_refusals == 0);

    // ---- the signature length a key can produce
    check("the manifest key takes a 72-byte DER signature",
          hb_crypto_sig_len_for_key(1u) == 72);
    check("the evidence key takes a 384-byte RSA signature",
          hb_crypto_sig_len_for_key(2u) == 384);
    check("an unknown key expects no length", hb_crypto_sig_len_for_key(99u) == 0);

    printf("%d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
