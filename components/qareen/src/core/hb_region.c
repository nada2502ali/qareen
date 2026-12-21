#include "hb_region.h"
#include <stdio.h>
#include <string.h>

/* Conservative design caps, not legal advice: the device enforces the
 * narrowest of these until a domain is positively configured. */
static const hb_region_policy_t s_policies[] = {
    { HB_REGION_UNKNOWN, 1, 11, 14, "unknown-restrictive" },
    { HB_REGION_EU,      1, 13, 20, "EU" },
    { HB_REGION_EG,      1, 13, 20, "EG" },
    { HB_REGION_US,      1, 11, 20, "US" },
    { HB_REGION_JP,      1, 13, 20, "JP" },
};
static hb_region_t s_current = HB_REGION_UNKNOWN;
hb_region_t hb_region_current(void){ return s_current; }
const hb_region_policy_t *hb_region_policy(hb_region_t r){
    for(size_t i=0;i<sizeof s_policies/sizeof s_policies[0];i++)
        if(s_policies[i].region==r) return &s_policies[i];
    return &s_policies[0];
}
bool hb_region_channel_allowed(hb_region_t r,uint8_t channel){
    const hb_region_policy_t *p=hb_region_policy(r);
    return channel>=p->chan_min && channel<=p->chan_max;
}
uint8_t hb_region_next_channel(hb_region_t r,uint8_t current){
    const hb_region_policy_t *p=hb_region_policy(r);
    /* A channel outside the band, or the top of it, comes back to the first one
     * the region allows: the sweep wraps at the band, never at a literal. */
    if(current<p->chan_min||current>=p->chan_max) return p->chan_min;
    return (uint8_t)(current+1);
}
uint8_t hb_region_channel_count(hb_region_t r){
    const hb_region_policy_t *p=hb_region_policy(r);
    return (uint8_t)(p->chan_max-p->chan_min+1);
}
