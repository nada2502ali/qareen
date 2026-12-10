// deps: ../../components/qareen/interfaces/hb_hal_pins.c ../../components/qareen/interfaces/hb_board_claims.c
// The board profile is the only source of pin numbers, and the claim set is what
// every feature is refused against. Two hand-written lists drifted once already:
// the host claimed 37/34/33/2/1/12/10/7/6/5 while the device claimed the profile's
// pins, so the GPIO page rendered on the host proved nothing about the board (Q82).
// This test walks every profile in the generated table and compares the two.
#include <stdio.h>
#include <string.h>
#include "hb_hal.h"
#include "hb_board_profile.h"
#include "../../components/qareen/boards/hb_manifest_gen.c"

static int s_pass, s_fail;
static void check(const char *what, bool ok, const char *profile)
{
    if (ok) s_pass++;
    else { s_fail++; printf("  FAIL %s: %s\n", profile, what); }
}

// Every pin the profile names, in one array, so the count can be compared.
static int declared(const hb_board_profile_t *bp, int *out, int max)
{
    int n = 0;
#define PUT(field) do { if (bp->field >= 0 && n < max) out[n++] = bp->field; } while (0)
    PUT(cs); PUT(dc); PUT(sclk); PUT(mosi); PUT(rst); PUT(bl);
    for (int i = 0; i < HB_PANEL_DATA_PINS; i++) PUT(data[i]);
    PUT(wr); PUT(rd); PUT(in_a); PUT(in_b); PUT(in_key); PUT(user_key);
    PUT(radio_cs); PUT(radio_irq); PUT(radio_busy); PUT(radio_rst); PUT(radio_dio1);
    PUT(radio_sw0); PUT(radio_sw1);
    PUT(i2c_sda); PUT(i2c_scl); PUT(sd_cs); PUT(sd_mosi); PUT(sd_miso); PUT(sd_sclk);
    PUT(pwr_en); PUT(batt_adc);
    for (int i = 0; i < 3; i++) PUT(kb_sel[i]);
    for (int i = 0; i < HB_KB_IN_MAX; i++) PUT(kb_in[i]);
#undef PUT
    return n;
}

int main(void)
{
    size_t n = sizeof(s_profiles) / sizeof(s_profiles[0]);
    for (size_t i = 0; i < n; i++) {
        const hb_board_profile_t *bp = &s_profiles[i];
        hb_hal_pin_reset();
        hb_board_claim_pins(bp);
        int want[64];
        const int nw = declared(bp, want, 64);
        // 1. every pin the profile names is held, and the holder is named
        for (int k = 0; k < nw; k++) {
            check("a declared pin is claimed", hb_hal_pin_claimed(want[k]), bp->id);
            const char *who = hb_hal_pin_owner(want[k]);
            check("the claim carries a holder name", who && who[0], bp->id);
        }
        // 2. nothing else is held: the claimed count equals the distinct declared
        //    pins, so a driver cannot take a pin the profile never named
        int claimed[64];
        const int nc = hb_hal_pin_claimed_list(claimed, NULL, 64);
        int distinct = 0;
        for (int k = 0; k < nw; k++) {
            bool seen = false;
            for (int j = 0; j < k; j++) if (want[j] == want[k]) seen = true;
            if (!seen) distinct++;
        }
        check("no pin is claimed that the profile does not name", nc == distinct, bp->id);
    }
    // The battery divider's channel is arithmetic on the profile's pin, so it can be
    // checked without a device: a named pin maps to an ADC1 channel, and -1 (no
    // divider) maps to nothing. This is the half of Q83 that the host can prove.
    for (size_t i = 0; i < n; i++) {
        const hb_board_profile_t *bp = &s_profiles[i];
        const int ch = hb_adc1_channel_for_pin(bp->batt_adc);
        if (bp->batt_adc < 0) check("no divider pin maps to no channel", ch < 0, bp->id);
        else {
            check("the divider pin maps to a channel", ch >= 0, bp->id);
            check("the channel belongs to that pin", ch == bp->batt_adc - 1, bp->id);
        }
        if (bp->batt_adc > 0) check("the divider pin is held by the profile",
                                    hb_hal_pin_claimed(bp->batt_adc), bp->id);
    }

    printf("%d passed, %d failed (%d profiles)\n", s_pass, s_fail, (int)n);
    return s_fail ? 1 : 0;
}
