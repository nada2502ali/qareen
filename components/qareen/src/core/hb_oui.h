/* A4 NEIGHBOURHOOD: the vendor behind a BSSID, from a short compiled table.
 *
 * The table is short on purpose and says so. The IEEE registry holds 40,797 assignments; a build that carried them all
 * would be a megabyte of flash to answer a question a person asks about six access points on one screen. What ships is
 * 48 prefixes for the vendors a home network actually contains, and the page writes "unknown - table is short" for
 * everything else rather than letting a missing prefix read as an unknown vendor.
 *
 * Two answers, and neither of them is a guess:
 *   - a prefix in the table reads its vendor;
 *   - a prefix that is not, or an address that is locally administered, reads nothing at all.
 * A locally administered address is the second case even when its first three bytes match the table, because such an
 * address was made up by a device or a phone's randomiser and the vendor it copies is not the vendor that sent it.
 *
 * Source of the assignments: the IEEE MA-L registry, oui.csv, fetched 2026-12-29. The labels are short forms written
 * for a 6-row page, not the registry's own text.
 */
#ifndef HB_OUI_H
#define HB_OUI_H

#include <stdint.h>
#include <stddef.h>

/* The vendor for this address, or NULL when the table does not hold its prefix or the address is locally administered. */
const char *hb_oui_vendor(const uint8_t mac[6]);

/* How many prefixes the table holds: the page says this number beside the column so a reader can judge the answer. */
size_t hb_oui_count(void);

#endif
