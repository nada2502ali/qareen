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
    if (!ie || !out || len < 8) return false;
    memset(out, 0, sizeof *out);

    const uint16_t version = (uint16_t)(ie[0] | (ie[1] << 8));
    if (version != 1) return false;

    int i = 2;                                   // version
    if (i + 4 > len) return false;
    read_cipher(out, &ie[i]);                    // group data cipher suite
    i += 4;

    if (i + 2 > len) return false;
    int pc = ie[i] | (ie[i + 1] << 8);
    i += 2;
    if (pc < 0 || pc > 4) return false;           // 4 is the most any real AP sends
    if (i + 4 * pc > len) return false;
    out->pairwise_count = (uint8_t)pc;
    for (int k = 0; k < pc; k++, i += 4) read_cipher(out, &ie[i]);

    if (i + 2 > len) return false;
    int ac = ie[i] | (ie[i + 1] << 8);
    i += 2;
    if (ac < 0 || ac > 8) return false;
    if (i + 4 * ac > len) return false;
    out->akm_count = (uint8_t)ac;
    for (int k = 0; k < ac; k++, i += 4) read_akm(out, &ie[i]);

    out->transition = out->sae && out->psk;

    if (i + 2 <= len) {
        uint16_t caps = (uint16_t)(ie[i] | (ie[i + 1] << 8));
        out->pmf_capable = (caps & 0x0080) != 0;      // MFPC
        out->pmf_required = (caps & 0x0040) != 0;     // MFPR
    }
    /* SAE and OWE require PMF by specification. If the capabilities field is
     * absent or understates that, the AKM is still the stronger statement for
     * a passive detector: protected management frames are not a place this
     * radio should claim it can count forged deauths. */
    if (out->sae || out->owe) {
        out->pmf_capable = true;
        out->pmf_required = true;
    }
    return true;
}
