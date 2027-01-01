#pragma once
/* A7 SURVEILLANCE WATCH: the signatures that say "this might be a camera", and what each one is worth.
 *
 * Three tables, because the three kinds of evidence are not the same kind of fact:
 *   the address   - a prefix the IEEE registry assigned to a maker of cameras, ALPR units or body cameras. High, because
 *                   the assignment is the registry's, not ours;
 *   the network name - a default SSID a camera brand ships. Medium at best, because a person can name their own network
 *                   anything;
 *   the advertisement - a company identifier or a service UUID a maker's glasses or a skimmer uses. High when it is the
 *                   vendor's own identifier, Medium when the identifier is shared with other products.
 *
 * Every row carries the sentence that says why it is that tier. A row whose evidence is not written down does not ship,
 * because a false positive here is an accusation about someone's room.
 *
 * Source: the IEEE MA-L registry, oui.csv, fetched 2027-01-01. A prefix in this table is a prefix the registry assigned
 * to that organization on that date; where the registry holds no assignment for a maker the survey names (Insta360's
 * cameras, Axon's body cameras), there is no row and the page's coverage line is where that absence belongs.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "hb_ble_adv.h"
#include "hb_detect.h"

/* The date this table was compiled from the registry. The page draws it: a table that cannot say when it was written is
 * a table whose misses cannot be explained. */
#define HB_SURV_TABLE_DATE "2027-01-01"

typedef struct {
    uint8_t prefix[3];
    const char *vendor;
    hb_conf_t tier;
    const char *evidence;
} hb_surv_row_t;

/* The row this address matches, or NULL. A locally administered address matches nothing, for the reason hb_oui.c gives:
 * such an address was made up by the device, and the vendor it copies is not the vendor that sent it. */
const hb_surv_row_t *hb_surv_by_addr(const uint8_t mac[6]);

/* The row this network name matches, written into `out`. The match is the vendor's default prefix, and the row it
 * fills is the Medium-tier one the table holds for it. */
bool hb_surv_by_ssid(const char *ssid, hb_surv_row_t *out);

/* The advertisement side is not in this table yet, and that is a decision rather than an omission: the identifiers the
 * survey names (Meta's glasses, the card skimmers) are company identifiers and service UUIDs, which the Bluetooth SIG
 * assigns, and the IEEE registry this table is compiled from does not carry them. The page's coverage line says the BLE
 * side is not in this build; the row it would add lands the day the SIG's list is fetched and dated here. */

/* One row by index, for the check that no row claims a locally administered prefix: a registry assignment never has
 * bit 0x02 of its first octet set, so a row that does was typed wrongly and would let a made-up address read as a
 * vendor's. */
const hb_surv_row_t *hb_surv_row(size_t i);

/* How many address prefixes the table holds: the page prints it beside the date so a reader can judge the answer. */
size_t hb_surv_count(void);

/* The tier's own word, in the page's language. */
const char *hb_surv_tier_name(hb_conf_t t);
