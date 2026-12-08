// deps: ../../components/qareen/src/core/hb_rsn.c
#include <stdio.h>
#include <string.h>
#include "hb_rsn.h"

static int s_pass, s_fail;

static void check(const char *name, bool got, bool want)
{
    if (got == want) s_pass++;
    else { s_fail++; printf("FAIL %s: got %d want %d\n", name, (int)got, (int)want); }
}

// A WPA2-PSK RSN element body: version, group CCMP, 1 pairwise CCMP, 1 AKM PSK.
static const uint8_t PSK[] = {
    0x01, 0x00,
    0x00, 0x0f, 0xac, 0x04,
    0x01, 0x00, 0x00, 0x0f, 0xac, 0x04,
    0x01, 0x00, 0x00, 0x0f, 0xac, 0x02,
    0x00, 0x00,
};

int main(void)
{
    hb_rsn_info_t r;
    uint8_t b[sizeof PSK];

    // No PMF bits set: a WPA2 network that does not protect management frames.
    memcpy(b, PSK, sizeof b);
    check("psk parses", hb_rsn_parse(b, sizeof b, &r), true);
    check("psk pmf_capable", r.pmf_capable, false);
    check("psk pmf_required", r.pmf_required, false);
    check("psk sae", r.sae, false);
    check("psk pairwise", r.pairwise_count == 1, true);
    check("psk category", r.psk && !r.enterprise && !r.transition, true);

    // MFPC only: transition mode, PMF possible but not demanded.
    memcpy(b, PSK, sizeof b);
    b[18] = 0x80;
    check("mfpc parses", hb_rsn_parse(b, sizeof b, &r), true);
    check("mfpc capable", r.pmf_capable, true);
    check("mfpc not required", r.pmf_required, false);

    // MFPC and MFPR: the BSS requires PMF, so a forged deauth never reaches us.
    memcpy(b, PSK, sizeof b);
    b[18] = 0xc0;
    check("mfpr parses", hb_rsn_parse(b, sizeof b, &r), true);
    check("mfpr required", r.pmf_required, true);

    // WPA3-SAE: AKM suite type 8, and PMF required by the specification.
    memcpy(b, PSK, sizeof b);
    b[17] = 0x08;
    b[18] = 0xc0;
    check("sae parses", hb_rsn_parse(b, sizeof b, &r), true);
    check("sae detected", r.sae, true);
    check("sae pmf required", r.pmf_required, true);

    // Enterprise AKM is its own category, not PSK with a different label.
    memcpy(b, PSK, sizeof b);
    b[17] = 0x01;
    check("enterprise parses", hb_rsn_parse(b, sizeof b, &r), true);
    check("enterprise category", r.enterprise && !r.psk && !r.sae, true);

    // SAE alone is WPA3, not transition mode. Transition needs PSK too.
    memcpy(b, PSK, sizeof b);
    b[17] = 0x08;
    check("sae alone parses", hb_rsn_parse(b, sizeof b, &r), true);
    check("sae alone not transition", r.sae && !r.psk && !r.transition, true);
    {
        uint8_t trans[24];
        memcpy(trans, PSK, 18);
        trans[12] = 0x02; trans[13] = 0x00;              // two AKM suites
        trans[14] = 0x00; trans[15] = 0x0f; trans[16] = 0xac; trans[17] = 0x08;
        trans[18] = 0x00; trans[19] = 0x0f; trans[20] = 0xac; trans[21] = 0x02;
        trans[22] = 0xc0; trans[23] = 0x00;
        check("transition parses", hb_rsn_parse(trans, sizeof trans, &r), true);
        check("transition category", r.sae && r.psk && r.transition, true);
    }

    // OWE and WEP are named facts, not open/unknown by omission.
    memcpy(b, PSK, sizeof b);
    b[17] = 0x12;
    check("owe parses", hb_rsn_parse(b, sizeof b, &r), true);
    check("owe category and pmf", r.owe && r.pmf_required, true);
    memcpy(b, PSK, sizeof b);
    b[11] = 0x05;
    check("wep pairwise parses", hb_rsn_parse(b, sizeof b, &r), true);
    check("wep category", r.wep, true);

    // A vendor suite ending in 8 is not SAE.
    memcpy(b, PSK, sizeof b);
    b[14] = 0x00; b[15] = 0x50; b[16] = 0xf2; b[17] = 0x08;
    check("vendor akm parses", hb_rsn_parse(b, sizeof b, &r), true);
    check("vendor akm not sae", !r.sae && !r.psk && !r.enterprise, true);

    // Malformed elements must be refused, not half-read.
    check("short refused", hb_rsn_parse(PSK, 6, &r), false);
    check("empty refused", hb_rsn_parse(PSK, 0, &r), false);
    memcpy(b, PSK, sizeof b);
    b[0] = 0x02;
    check("version refused", hb_rsn_parse(b, sizeof b, &r), false);
    check("null refused", hb_rsn_parse(NULL, 20, &r), false);

    memcpy(b, PSK, sizeof b);
    b[6] = 0xff;                       // pairwise count of 255 with no suites behind it
    check("bogus pairwise refused", hb_rsn_parse(b, sizeof b, &r), false);

    memcpy(b, PSK, sizeof b);
    b[12] = 0x03;                      // three AKM suites, one present
    check("bogus akm refused", hb_rsn_parse(b, sizeof b, &r), false);

    // Capabilities absent: a legal element that claims nothing about PMF.
    memcpy(b, PSK, sizeof b);
    check("no caps parses", hb_rsn_parse(b, (int)sizeof b - 2, &r), true);
    check("no caps capable", r.pmf_capable, false);
    check("no caps required", r.pmf_required, false);

    // Transition caps MFPC-only: PMF capable, not required.
    {
        uint8_t trans[24];
        memcpy(trans, PSK, 18);
        trans[12] = 0x02; trans[13] = 0x00;
        trans[14] = 0x00; trans[15] = 0x0f; trans[16] = 0xac; trans[17] = 0x08;
        trans[18] = 0x00; trans[19] = 0x0f; trans[20] = 0xac; trans[21] = 0x02;
        trans[22] = 0x80; trans[23] = 0x00;
        check("transition mfpc parses", hb_rsn_parse(trans, sizeof trans, &r), true);
        check("transition pmf capable not required",
              r.pmf_capable && !r.pmf_required, true);
    }
    // Newer AKMs classify instead of falling to unknown.
    memcpy(b, PSK, sizeof b); b[17] = 24;
    check("sae-ext-key parses", hb_rsn_parse(b, sizeof b, &r), true);
    check("sae-ext-key is sae", r.sae && r.pmf_required, true);
    memcpy(b, PSK, sizeof b); b[17] = 14;
    check("fils parses", hb_rsn_parse(b, sizeof b, &r), true);
    check("fils is enterprise", r.enterprise, true);
    // A refusal leaves zeros, and half a caps field is malformed.
    memset(&r, 0xFF, sizeof r);
    check("half caps refused", hb_rsn_parse(PSK, (int)sizeof PSK - 1, &r), false);
    check("refusal zeroes output", !r.sae && !r.psk && r.akm_count == 0, true);
    // Many suites present: read them, do not lose the element.
    {
        uint8_t many[64];
        memcpy(many, PSK, 6);
        many[6] = 5; many[7] = 0;
        for (int k = 0; k < 5; k++) {
            many[8 + 4*k] = 0x00; many[9 + 4*k] = 0x0f;
            many[10 + 4*k] = 0xac; many[11 + 4*k] = 0x04;
        }
        size_t at = 28;
        many[at++] = 1; many[at++] = 0;
        many[at++] = 0x00; many[at++] = 0x0f; many[at++] = 0xac; many[at++] = 0x08;
        many[at++] = 0xc0; many[at++] = 0x00;
        check("five pairwise parses", hb_rsn_parse(many, (int)at, &r), true);
        check("five pairwise keeps sae", r.sae && r.pairwise_count == 5, true);
    }

    printf("%d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
