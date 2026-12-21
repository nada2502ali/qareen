// Region compliance and TX power caps by design. Unknown domain fails
// closed to the most restrictive set. This module only ever narrows what
// a transmitter may do; it has no bypass path.
#ifndef HB_REGION_H
#define HB_REGION_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
    HB_REGION_UNKNOWN = 0,  // fail-closed default
    HB_REGION_EU,
    HB_REGION_EG,
    HB_REGION_US,
    HB_REGION_JP,
} hb_region_t;

typedef struct {
    hb_region_t region;
    uint8_t chan_min, chan_max;   // 2.4 GHz channels permitted
    int8_t max_tx_dbm;            // conducted cap this design enforces
    const char *name;
} hb_region_policy_t;

const hb_region_policy_t *hb_region_policy(hb_region_t r);
/* Configured domain; UNKNOWN (restrictive) until positively set. */
hb_region_t hb_region_current(void);
bool hb_region_channel_allowed(hb_region_t r, uint8_t channel);
/* The band a receive sweep may move through, and how wide it is. A sweep that
 * hops on a literal 13 spends dwells outside the band on every domain that
 * allows 1 to 11, so the bound lives here and the caller holds no number. */
uint8_t hb_region_next_channel(hb_region_t r, uint8_t current);
uint8_t hb_region_channel_count(hb_region_t r);
#endif
