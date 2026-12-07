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
    int same = 0, reached = 0, allowed = 0, unv_allow = 0;
    for (unsigned e = 0; e < (unsigned)HB_EFFECT__COUNT; e++) {
        hb_gate_inputs_t refused = { 0 };
        refused.boot = HB_BOOT_REFUSED;
        hb_gate_inputs_t unv = { 0 };
        unv.boot = HB_BOOT_UNVERIFIABLE;
        const hb_gate_decision_t d_ref = hb_gate_eval((hb_effect_t)e, &refused);
        const hb_gate_decision_t d_unv = hb_gate_eval((hb_effect_t)e, &unv);
        if (d_ref == HB_GATE_ALLOW) allowed++;
        if (d_unv == HB_GATE_ALLOW) unv_allow++;
        // The register outranks the image state, so those effects answer the same for
        // both; every effect that reaches the image check must be told apart (Q100).
        if (d_ref == HB_GATE_REFUSED_REGISTER) continue;
        reached++;
        if (d_ref == d_unv) same++;
    }
    check("a refused image allows no effect", allowed == 0);
    check("an unverifiable image allows no effect", unv_allow == 0);
    check("a wrong image and an uncheckable one are never the same verdict", same == 0);
    check("the image check is reached by some effect", reached > 0);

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
    check("the manifest key's maximum DER signature is 72 bytes",
          hb_crypto_sig_len_for_key(1u) == 72);
    /* The range, and the reason it is a range: 40 signings with the repo's fixture key
     * came out 12 at 70 bytes, 20 at 71 and 8 at 72, so a check that demanded 72 refused
     * 32 valid signatures as forgeries (Q97). */
    check("a 70-byte signature is one the key could have produced",
          hb_boot_sig_len_ok(70, 72));
    check("a 71-byte signature is one the key could have produced",
          hb_boot_sig_len_ok(71, 72));
    check("a 72-byte signature is one the key could have produced",
          hb_boot_sig_len_ok(72, 72));
    /* 67 and 68 are both lengths this key can produce: DER trims a leading zero from
     * either integer, so a 67-byte signature is about a 1-in-128 event. The floor used to
     * sit at 68 and refused it (Q116) - arithmetic, not measurement. */
    check("a 68-byte signature is a length the key could have produced",
          hb_boot_sig_len_ok(68, 72));
    check("so is a 67-byte one", hb_boot_sig_len_ok(67, 72));
    check("a DER sequence of two integers cannot be shorter than 8 bytes",
          !hb_boot_sig_len_ok(7, 72));
    check("a 73-byte signature is not", !hb_boot_sig_len_ok(73, 72));
    check("an empty signature is not", !hb_boot_sig_len_ok(0, 72));
    check("the evidence key takes a 384-byte RSA signature",
          hb_crypto_sig_len_for_key(2u) == 384);
    check("an unknown key expects no length", hb_crypto_sig_len_for_key(99u) == 0);

    /* Q13: one predicate decides the recovery surface, and the UI and the console both
     * ask it. Before it existed they answered differently - the UI sent everything but
     * VERIFIED to a full-screen stop, the console called ABSENT normal - so every board
     * built from source booted into a stop screen nobody could get past. */
    check("VERIFIED needs no recovery", !hb_boot_requires_recovery(HB_BOOT_VERIFIED));
    check("ABSENT is a development board, not a device in trouble",
          !hb_boot_requires_recovery(HB_BOOT_ABSENT));
    check("REFUSED needs recovery", hb_boot_requires_recovery(HB_BOOT_REFUSED));
    check("UNVERIFIABLE needs recovery", hb_boot_requires_recovery(HB_BOOT_UNVERIFIABLE));

    /* Q119: the refusal sentence is built from the guard's own numbers, and this checks
     * both ends against the guard itself rather than against literals - otherwise the
     * number has just moved to a second place. */
    {
        char line[96];
        const size_t want = 72;
        hb_boot_sig_range_str(line, sizeof line, 200, 1, (unsigned)want);
        char floor_txt[16], ceil_txt[16];
        snprintf(floor_txt, sizeof floor_txt, "produces %u to", (unsigned)HB_SIG_DER_MIN);
        snprintf(ceil_txt, sizeof ceil_txt, "to %u", (unsigned)want);
        check("the refusal sentence names the guard's floor",
              strstr(line, floor_txt) != NULL);
        check("the refusal sentence names the guard's ceiling",
              strstr(line, ceil_txt) != NULL);
        check("the floor in the sentence is one the guard refuses below",
              !hb_boot_sig_len_ok(HB_SIG_DER_MIN - 1, want));
        check("the floor in the sentence is one the guard accepts",
              hb_boot_sig_len_ok(HB_SIG_DER_MIN, want));
        check("the ceiling in the sentence is one the guard accepts",
              hb_boot_sig_len_ok(want, want));
        check("one byte past the ceiling is refused", !hb_boot_sig_len_ok(want + 1, want));
    }

    printf("%d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
