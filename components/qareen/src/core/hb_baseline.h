// Q357: the only writer of HB_EFFECT_BASELINE_SET.
//
// Row 11r, decided 2026-12-09: nothing in the tree calls it, so the baseline is a constant for the life of the
// boot, which is what its RAM-only design already said. The other branch the row offered - the scan path records
// what it saw - needs a surface that shows a scan result and an operator action on it, and neither exists. Until
// one does, this is the constant, and host/tests/callers-baseline.txt carries the entry that says so.
//
// It is not in hb_detect.c because that file is dependency-free on purpose - it is what test_detect links and
// the rule vectors are its contract - and this needs the gate. Measured: putting it there made that suite link
// hb_sys.c and fail on heap_caps_get_free_size, hb_hal_power_battery and hb_hal_board_psram_total_kb.
#ifndef HB_BASELINE_H
#define HB_BASELINE_H

#include <stdbool.h>
#include <stdint.h>
#include "hb_types.h"
#include "hb_effect.h"

/* Mark a network known, or forget one, through the gate. The authorisation record is written before the change
 * and the outcome record after it, and the boot id in the authorisation record is what scopes the claim: the
 * baseline is RAM only, so a mark is a decision for this boot and no other.
 *
 * Returns HB_ERR_PERM when the gate refuses, so a caller can tell a refusal from a failure, and HB_ERR_ARG for a
 * forget of a network that is not there - which is a decision the record still carries. */
hb_result_t hb_baseline_set(const char *ssid, uint8_t sec, const uint8_t bssid[6], bool forget,
                            const char *source);

/* The body, exposed so a host test can read the proof it builds. The gate path is measured through
 * hb_baseline_set(); this exists because the proof is the only control this effect has and a proof nobody can
 * assert on is a proof nobody has checked. */
hb_result_t hb_baseline_body(void *ctx, hb_effect_proof_t *proof);

typedef struct {
    const char *ssid;
    uint8_t sec;
    const uint8_t *bssid;
    bool forget;
} hb_baseline_change_t;

#endif
