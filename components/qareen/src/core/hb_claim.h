#pragma once
#include <stdbool.h>
#include <stdint.h>

// Claim policy for detections. The type is hb_detect_claim_t, not hb_claim_t:
// the claim register (hb_claims.h) owns that name for its row type, and the
// collision stayed latent only because no translation unit included both
// headers until the defense app needed the gated baseline writer. One rule on its own is a low-confidence
// observation, two independent rules make it consistent, and only a fact rule
// (something the device actually observed and can point at) may be printed as a
// fact. Nothing here may be rendered as certainty without that.
typedef enum {
    HB_CLAIM_UNKNOWN = 0,   // nothing measured
    HB_CLAIM_LOW,           // one rule fired
    HB_CLAIM_MEDIUM,        // two independent rules fired
    HB_CLAIM_FACT,          // an observed fact, e.g. a frame that was read
} hb_detect_claim_t;

hb_detect_claim_t hb_detect_claim_from_rules(int independent_rules, bool fact_rule);
const char *hb_detect_claim_label(hb_detect_claim_t c);
