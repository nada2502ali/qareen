/* C01: the trust-on-first-use state table. See hb_trust.h.
 *
 * The order of the checks is the design: a card that cannot be read is decided before anything
 * the store says, because the chain is the authority and an unreadable chain means this device
 * cannot know whether it was ever provisioned. A store that will not parse is decided before the
 * chain is consulted at all, because a store that lies about its own contents must never be read
 * as "empty" and handed the first-use path. */
#include "hb_trust.h"

hb_trust_state_t hb_trust_decide(const hb_trust_facts_t *f)
{
    if (!f) return HB_TRUST_CORRUPT;
    if (!f->card_readable) return HB_TRUST_NO_CARD;
    if (!f->store_parsed) return HB_TRUST_CORRUPT;
    if (f->store_has_key) {
        /* A key the chain does not record is a key nobody can account for. */
        return f->chain_has_this ? HB_TRUST_TRUSTED : HB_TRUST_CORRUPT;
    }
    /* No key in the store. Whether that is first use or loss is the chain's answer, not ours. */
    return f->chain_has_any ? HB_TRUST_LOST : HB_TRUST_UNPROVISIONED;
}

const char *hb_trust_state_name(hb_trust_state_t s)
{
    switch (s) {
    case HB_TRUST_UNPROVISIONED: return "never provisioned";
    case HB_TRUST_TRUSTED:       return "trusted";
    case HB_TRUST_LOST:          return "key lost";
    case HB_TRUST_CORRUPT:       return "store corrupt";
    case HB_TRUST_NO_CARD:       return "no card";
    default:                     return "unknown";
    }
}

const char *hb_trust_refusal(hb_trust_state_t s)
{
    switch (s) {
    case HB_TRUST_UNPROVISIONED:
        return NULL;   /* allowed, with a confirmation */
    case HB_TRUST_TRUSTED:
        return NULL;   /* allowed when the key matches; a mismatch has its own sentence */
    case HB_TRUST_NO_CARD:
        return "refused: the device needs the card its evidence is written to - insert the case "
               "card and try again";
    case HB_TRUST_LOST:
        return "refused: the chain records a trusted key this device no longer has. That is loss, "
               "not a new device. Replace the trusted key from Settings or the console.";
    case HB_TRUST_CORRUPT:
        return "refused: the trust store does not match the chain record for it. Replace the "
               "trusted key from Settings or the console; this device will not learn a new key "
               "by itself.";
    default:
        return "refused: the trust store is in a state this build does not understand.";
    }
}

const char *hb_trust_first_use_sentence(void)
{
    return "This device has never verified a token. It will trust this key from now on. "
           "Compare the fingerprint with the one your signer prints.";
}
