#include "hb_rsn.h"
#include <string.h>

static bool standard_suite(const uint8_t *suite)
{
    return suite[0] == 0x00 && suite[1] == 0x0f && suite[2] == 0xac;
}

static void read_cipher(hb_rsn_info_t *out, const uint8_t *suite)
{
    if (!standard_suite(suite)) return;
    if (suite[3] == 1 || suite[3] == 5) out->wep = true;  // WEP-40 / WEP-104
}

static void read_akm(hb_rsn_info_t *out, const uint8_t *suite)
{
    if (!standard_suite(suite)) return;
    switch (suite[3]) {
    case 1:   // 802.1X
    case 3:   // FT-802.1X
    case 5:   // 802.1X-SHA256
    case 11:  // 802.1X Suite B
    case 12:  // 802.1X Suite B-192
    case 13:  // FT-802.1X-SHA384
    case 14:  // FILS-SHA256
    case 15:  // FILS-SHA384
    case 16:  // FT-FILS-SHA256
    case 17:  // FT-FILS-SHA384
    case 22:  // 802.1X-SHA384
    case 23:  // FT-802.1X-SHA384 (802.11be)
        out->enterprise = true;
        break;
    case 2:   // PSK
    case 4:   // FT-PSK
    case 6:   // PSK-SHA256
    case 19:  // FT-PSK-SHA384
    case 20:  // PSK-SHA384
        out->psk = true;
        break;
    case 8:   // SAE
    case 9:   // FT-SAE
    case 24:  // SAE-EXT-KEY
    case 25:  // FT-SAE-EXT-KEY
        out->sae = true;
        break;
    case 18:  // OWE
        out->owe = true;
        break;
    default:
        break;
    }
}

bool hb_rsn_parse(const uint8_t *ie, int len, hb_rsn_info_t *out)
{
    if (!out) return false;
    memset(out, 0, sizeof *out);   /* a refusal leaves zeros, never a half-parse */
    if (!ie || len < 8) return false;

    hb_rsn_info_t tmp;
    memset(&tmp, 0, sizeof tmp);
    const uint16_t version = (uint16_t)(ie[0] | (ie[1] << 8));
    if (version != 1) return false;

    int i = 2;                                   // version
    if (i + 4 > len) return false;
    read_cipher(&tmp, &ie[i]);                   // group data cipher suite
    i += 4;

    if (i + 2 > len) return false;
    const int pc = ie[i] | (ie[i + 1] << 8);
    i += 2;
    if (pc == 0 || i + 4 * pc > len) return false;
    tmp.pairwise_count = (uint8_t)(pc > 255 ? 255 : pc);
    /* Every suite present is read; a long list is a fact about the AP, not a
     * reason to lose its PMF and class entirely. */
    for (int k = 0; k < pc; k++, i += 4) read_cipher(&tmp, &ie[i]);

    if (i + 2 > len) return false;
    const int ac = ie[i] | (ie[i + 1] << 8);
    i += 2;
    if (ac == 0 || i + 4 * ac > len) return false;
    tmp.akm_count = (uint8_t)(ac > 255 ? 255 : ac);
    for (int k = 0; k < ac; k++, i += 4) read_akm(&tmp, &ie[i]);

    tmp.transition = tmp.sae && tmp.psk;

    if (i + 1 == len) return false;              // half a capabilities field
    if (i + 2 <= len) {
        const uint16_t caps = (uint16_t)(ie[i] | (ie[i + 1] << 8));
        tmp.pmf_capable = (caps & 0x0080) != 0;      // MFPC
        tmp.pmf_required = (caps & 0x0040) != 0;     // MFPR
        if (tmp.pmf_required) tmp.pmf_capable = true;
    }
    /* SAE-only and OWE require PMF by specification. Transition mode
     * (SAE+PSK) does not: PSK clients cannot do PMF, so the caps field is
     * the statement there and forcing required would mark a transition
     * network blind when its deauths are in fact countable. */
    if ((tmp.sae && !tmp.psk) || tmp.owe) {
        tmp.pmf_capable = true;
        tmp.pmf_required = true;
    }
    *out = tmp;
    return true;
}
