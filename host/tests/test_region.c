// deps: ../../components/qareen/src/core/hb_region.c
// The band a receive sweep may use, from the region that owns it.
//
// The defense app hopped a literal 13 channels on every domain, including the two
// that allow 1 to 11 - unknown-restrictive, which is the fail-closed default, and
// US - so two dwells of every thirteen sat outside the band, and the channel row
// said "of 13" on a domain that permits eleven. The bound lives in the region
// module now, and the caller holds no number to get wrong.
#include "hb_region.h"
#include <stdio.h>

static int s_fail, s_pass;
#define CHECK(cond, name) do { \
    if (cond) { s_pass++; } \
    else { s_fail++; printf("FAIL %s (line %d)\n", name, __LINE__); } \
} while (0)

int main(void)
{
    CHECK(hb_region_channel_count(HB_REGION_UNKNOWN) == 11, "unknown-restrictive allows 11 channels");
    CHECK(hb_region_channel_count(HB_REGION_US) == 11, "US allows 11 channels");
    CHECK(hb_region_channel_count(HB_REGION_EU) == 13, "EU allows 13 channels");
    CHECK(hb_region_channel_count(HB_REGION_JP) == 13, "JP allows 13 channels");

    CHECK(hb_region_next_channel(HB_REGION_UNKNOWN, 10) == 11, "unknown: 10 moves to 11");
    CHECK(hb_region_next_channel(HB_REGION_UNKNOWN, 11) == 1, "unknown: 11 wraps to 1, not to 12");
    CHECK(hb_region_next_channel(HB_REGION_US, 11) == 1, "US: 11 wraps to 1");
    CHECK(hb_region_next_channel(HB_REGION_EU, 11) == 12, "EU: 11 moves to 12");
    CHECK(hb_region_next_channel(HB_REGION_EU, 13) == 1, "EU: 13 wraps to 1");

    /* A channel the band does not hold comes back to its first one rather than
     * stepping past it: a sweep that starts off-band corrects itself. */
    CHECK(hb_region_next_channel(HB_REGION_UNKNOWN, 13) == 1, "unknown: an off-band 13 comes back to 1");
    CHECK(hb_region_next_channel(HB_REGION_UNKNOWN, 0) == 1, "unknown: 0 comes back to 1");

    /* The property the app relies on: no sequence of hops leaves the band. */
    const hb_region_t regions[] = { HB_REGION_UNKNOWN, HB_REGION_EU, HB_REGION_EG,
                                    HB_REGION_US, HB_REGION_JP };
    int off_band = 0, seen_top = 0;
    for (size_t i = 0; i < sizeof regions / sizeof regions[0]; i++) {
        uint8_t ch = hb_region_policy(regions[i])->chan_min;
        for (int step = 0; step < 40; step++) {
            if (!hb_region_channel_allowed(regions[i], ch)) off_band++;
            if (ch == hb_region_policy(regions[i])->chan_max) seen_top++;
            ch = hb_region_next_channel(regions[i], ch);
        }
    }
    CHECK(off_band == 0, "40 hops per region stay inside the band");
    CHECK(seen_top == 15, "every region reaches its top channel in 40 hops (3 or 4 times)");

    printf("%d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
