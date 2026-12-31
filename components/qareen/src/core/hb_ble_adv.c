#include "hb_ble_adv.h"

#include <string.h>

/* AD types this parser reads. The rest of an advertisement is walked and ignored, not stored: a page that carried
 * every element would be an archive of what every device nearby was saying, which is a different feature. */
#define AD_UUID16_PARTIAL 0x02
#define AD_UUID16_COMPLETE 0x03
#define AD_NAME_SHORT 0x08
#define AD_NAME_COMPLETE 0x09
#define AD_SERVICE_DATA16 0x16
#define AD_MANUFACTURER 0xFF

#define APPLE_COMPANY_ID 0x004C

static uint16_t le16(const uint8_t *p) { return (uint16_t)(p[0] | ((uint16_t)p[1] << 8)); }

void hb_ble_adv_parse(const uint8_t *data, size_t len, hb_ble_adv_t *out)
{
    if (!out) return;
    memset(out, 0, sizeof *out);
    if (!data) return;

    /* The walk: one length octet, one type octet, then that many bytes of payload. An element is only read when its
     * whole length is inside the advertisement; the index is a size_t so a length of 0xFF cannot wrap it, and a zero
     * length ends the walk because the rest of the buffer is padding rather than a second advertisement. */
    for (size_t i = 0; i + 1 < len;) {
        const size_t flen = data[i];
        if (flen == 0) break;
        if (i + flen + 1 > len) break;
        const uint8_t ftype = data[i + 1];
        const uint8_t *pay = &data[i + 2];
        const size_t plen = flen - 1;

        switch (ftype) {
        case AD_NAME_SHORT:
        case AD_NAME_COMPLETE: {
            size_t n = plen;
            if (n > sizeof(out->name) - 1) n = sizeof(out->name) - 1;
            memcpy(out->name, pay, n);
            out->name[n] = 0;
            break;
        }
        case AD_MANUFACTURER:
            /* Two octets of company identifier, then vendor-defined data. The first manufacturer element wins: a
             * second one is not a second manufacturer, and taking the last would let an advertisement overwrite the
             * identity it was classified on. */
            if (plen >= 2 && !out->has_company) {
                out->company_id = le16(pay);
                out->has_company = true;
                if (out->company_id == APPLE_COMPANY_ID && plen >= 3) out->apple_type = pay[2];
            }
            break;
        case AD_UUID16_PARTIAL:
        case AD_UUID16_COMPLETE:
            for (size_t k = 0; k + 1 < plen && out->n_services < HB_BLE_ADV_SERVICES; k += 2)
                out->services[out->n_services++] = le16(&pay[k]);
            break;
        case AD_SERVICE_DATA16:
            /* A service-data element names the service it is for in its first two octets. Google's Find My Device
             * network advertises this way, so a parser that only read the declared-UUID elements would miss it. */
            if (plen >= 2 && out->n_services < HB_BLE_ADV_SERVICES)
                out->services[out->n_services++] = le16(pay);
            break;
        default:
            break;
        }
        i += flen + 1;
    }
}
