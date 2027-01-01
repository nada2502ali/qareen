// deps: ../../components/qareen/src/core/hb_surv.c
// A7: the surveillance table. Each tier is a claim about a person's room, so every case here asks what the row says and
// why: a High prefix, a Medium prefix that ships in many products, a name pattern, a locally administered address that
// must read nothing, and an address no one assigned.
#include <stdio.h>
#include <string.h>
#include "hb_surv.h"

static int failures, checks;

static void ok(const char *what, bool cond)
{
    checks++;
    if (!cond) {
        failures++;
        printf("FAIL %s\n", what);
    }
}

static void eq(const char *what, unsigned got, unsigned want)
{
    checks++;
    if (got != want) {
        failures++;
        printf("FAIL %s: got %u, want %u\n", what, got, want);
    }
}

int main(void)
{
    /* A Hikvision prefix the registry assigns: High, and the row says why. */
    static const uint8_t hik[6] = { 0x0C, 0x75, 0xD2, 0x11, 0x22, 0x33 };
    const hb_surv_row_t *r = hb_surv_by_addr(hik);
    ok("a registry-assigned camera prefix matches", r != NULL);
    ok("and reads the vendor", r && strcmp(r->vendor, "Hikvision") == 0);
    eq("and is High", r ? (unsigned)r->tier : 0, HB_CONF_HIGH);
    ok("and carries its evidence", r && r->evidence && strstr(r->evidence, "registry") != NULL);

    /* Tuya's prefix is a registry assignment too, and it is Medium: the modules ship in cameras and in everything else. */
    static const uint8_t tuya[6] = { 0x1C, 0x90, 0xFF, 0x01, 0x02, 0x03 };
    r = hb_surv_by_addr(tuya);
    ok("a shared prefix still matches", r != NULL);
    eq("and is Medium, not High", r ? (unsigned)r->tier : 0, HB_CONF_MEDIUM);

    /* A locally administered address whose first three bytes copy Hikvision's: the device made the address up, so the
     * vendor it copies is not the vendor that sent it, and an accusation cannot rest on it. */
    static const uint8_t laa[6] = { 0x0E, 0x75, 0xD2, 0x11, 0x22, 0x33 };
    ok("a locally administered address matches nothing", hb_surv_by_addr(laa) == NULL);

    /* The guard above is only as good as the table: a row typed with the locally administered bit set would let a
     * made-up address read as a vendor's. No registry assignment has that bit, so no row may. */
    {
        size_t bad = 0;
        for (size_t i = 0; i < hb_surv_count(); i++) {
            const hb_surv_row_t *row = hb_surv_row(i);
            if (!row || (row->prefix[0] & 0x02)) bad++;
        }
        eq("no row claims a locally administered prefix", (unsigned)bad, 0);
    }

    /* An address no one assigned: no row, and the page says the table is short rather than guessing. */
    static const uint8_t other[6] = { 0xDE, 0xAD, 0xBE, 0xEF, 0x01, 0x02 };
    ok("an address outside the table matches nothing", hb_surv_by_addr(other) == NULL);

    /* The name side: a default SSID is Medium at best, because a person can name their own network anything. */
    hb_surv_row_t out;
    memset(&out, 0, sizeof out);
    ok("a camera's default name matches", hb_surv_by_ssid("IPC-19216811", &out));
    eq("and is Medium at best", (unsigned)out.tier, HB_CONF_MEDIUM);
    ok("and carries its evidence", out.evidence && strstr(out.evidence, "default") != NULL);
    memset(&out, 0, sizeof out);
    ok("an ordinary network name matches nothing", !hb_surv_by_ssid("HomeWiFi", &out));
    ok("an empty name matches nothing", !hb_surv_by_ssid("", &out));

    /* The count is the table's own, and the page prints it beside the date so a reader can judge the answer. */
    eq("the count is the table's", (unsigned)hb_surv_count(), 27);
    ok("the table carries a date the page can draw", strlen(HB_SURV_TABLE_DATE) == 10);
    ok("and the tier has a word", strcmp(hb_surv_tier_name(HB_CONF_HIGH), "High") == 0);

    printf("test_surv: %d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
