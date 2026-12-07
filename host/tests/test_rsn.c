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

    // Malformed elements must be refused, not half-read.
    check("short refused", hb_rsn_parse(PSK, 6, &r), false);
    check("empty refused", hb_rsn_parse(PSK, 0, &r), false);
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

    printf("%d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
