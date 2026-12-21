#include "hb_claim.h"

hb_detect_claim_t hb_detect_claim_from_rules(int independent_rules, bool fact_rule)
{
    if (fact_rule) return HB_CLAIM_FACT;
    if (independent_rules >= 2) return HB_CLAIM_MEDIUM;
    if (independent_rules == 1) return HB_CLAIM_LOW;
    return HB_CLAIM_UNKNOWN;
}

const char *hb_detect_claim_label(hb_detect_claim_t c)
{
    switch ((int)c) {
    case HB_CLAIM_FACT:   return "observed";
    case HB_CLAIM_MEDIUM: return "consistent with";
    case HB_CLAIM_LOW:    return "possible";
    default:              return "not measured";
    }
}
