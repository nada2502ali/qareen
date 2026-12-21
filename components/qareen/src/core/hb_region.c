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
void hb_region_set_current(hb_region_t r){
    s_current = hb_region_policy(r)->region; /* unknown values stay restrictive */
}
const hb_region_policy_t *hb_region_policy(hb_region_t r){
    for(size_t i=0;i<sizeof s_policies/sizeof s_policies[0];i++)
        if(s_policies[i].region==r) return &s_policies[i];
    return &s_policies[0];
}
hb_region_t hb_region_from_code(const char *code){
    if(!code) return HB_REGION_UNKNOWN;
    if(!strcmp(code,"EU"))return HB_REGION_EU;
    if(!strcmp(code,"EG"))return HB_REGION_EG;
    if(!strcmp(code,"US"))return HB_REGION_US;
    if(!strcmp(code,"JP"))return HB_REGION_JP;
    return HB_REGION_UNKNOWN;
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
int8_t hb_region_clamp_tx_dbm(hb_region_t r,int8_t requested_dbm){
    const hb_region_policy_t *p=hb_region_policy(r);
    return requested_dbm>p->max_tx_dbm ? p->max_tx_dbm : requested_dbm;
}
bool hb_region_declaration(hb_region_t r,uint32_t perms,const char *target_kind,
                           const char *recorded_effect,hb_region_declaration_t *out){
    if(!perms||!target_kind||!target_kind[0]||!recorded_effect||!recorded_effect[0]||!out)
        return false;
    const hb_region_policy_t *p=hb_region_policy(r);
    memset(out,0,sizeof *out);
    out->perms=perms; out->needs_scope=true;
    snprintf(out->target_kind,sizeof out->target_kind,"%s",target_kind);
    snprintf(out->recorded_effect,sizeof out->recorded_effect,"%s",recorded_effect);
    out->chan_min=p->chan_min; out->chan_max=p->chan_max; out->max_tx_dbm=p->max_tx_dbm;
    return true;
}
