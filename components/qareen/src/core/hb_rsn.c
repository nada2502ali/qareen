#include "hb_rsn.h"
#include <string.h>

bool hb_rsn_parse(const uint8_t *ie, int len, hb_rsn_info_t *out)
{
    if (!ie || !out || len < 8) return false;
    memset(out, 0, sizeof *out);

    int i = 2;                                   // version
    if (i + 4 > len) return false;
    i += 4;                                      // group data cipher suite

    if (i + 2 > len) return false;
    int pc = ie[i] | (ie[i + 1] << 8);
    i += 2;
    if (pc < 0 || pc > 4) return false;           // 4 is the most any real AP sends
    if (i + 4 * pc > len) return false;
    out->pairwise_count = (uint8_t)pc;
    i += 4 * pc;

    if (i + 2 > len) return false;
    int ac = ie[i] | (ie[i + 1] << 8);
    i += 2;
    if (ac < 0 || ac > 8) return false;
    if (i + 4 * ac > len) return false;
    out->akm_count = (uint8_t)ac;
    /* Q559: the suite is four bytes - OUI then type - and only the last one was read, so any suite ending in 8 under
     * another OUI (00-0f-ac is not the only one that ends in 8) was read as SAE and the network was classified WPA3
     * with transition. All four, because this is what the glass says about a network a person is about to join. */
    for (int k = 0; k < ac; k++, i += 4)
        if (ie[i] == 0x00 && ie[i + 1] == 0x0f && ie[i + 2] == 0xac && ie[i + 3] == 8) out->sae = true;  // 00-0f-ac:8 = SAE

    if (i + 2 > len) return true;                 // capabilities absent: nothing claimed
    uint16_t caps = (uint16_t)(ie[i] | (ie[i + 1] << 8));
    out->pmf_capable = (caps & 0x0080) != 0;      // MFPC
    out->pmf_required = (caps & 0x0040) != 0;     // MFPR
    return true;
}
