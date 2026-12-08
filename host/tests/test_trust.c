// deps: ../../components/qareen/src/core/hb_trust.c ../tests/stub_hal.c
// C01: the trust-on-first-use state table, and the sentences a person reads.
//
// The table is the part that decides whether a device with a wiped store re-learns a root from
// whoever asks first, so the rows are asserted one at a time and named by what they are, not by
// an index. The strings are asserted verbatim because the operator reads them and because the
// no-card refusal has to name the card: a refusal a person cannot act on is not a refusal.
#include <stdio.h>
#include <string.h>
#include "hb_trust.h"

static int s_pass, s_fail;
static void check(const char *what, bool ok)
{
    if (ok) s_pass++;
    else { s_fail++; printf("  FAIL %s\n", what); }
}

/* A compound literal is an lvalue in C99, so its address is a fact set the call can read. */
#define FACTS(has_key, parsed, card, any, this_one) \
    (&(hb_trust_facts_t){ (has_key), (parsed), (card), (any), (this_one) })

int main(void)
{
    // ---- first use: nothing anywhere
    check("a fresh device is never provisioned",
          hb_trust_decide(FACTS(false, true, true, false, false)) == HB_TRUST_UNPROVISIONED);
    // ---- trusted: the store has the key and the chain records that same fingerprint
    check("a store the chain agrees with is trusted",
          hb_trust_decide(FACTS(true, true, true, true, true)) == HB_TRUST_TRUSTED);
    // ---- a key nobody recorded
    check("a key the chain does not record is corrupt",
          hb_trust_decide(FACTS(true, true, true, false, false)) == HB_TRUST_CORRUPT);
    check("a key the chain records under a different fingerprint is corrupt",
          hb_trust_decide(FACTS(true, true, true, true, false)) == HB_TRUST_CORRUPT);
    // ---- loss, which is the row this whole design exists for
    check("an empty store on a device the chain says was provisioned is loss",
          hb_trust_decide(FACTS(false, true, true, true, false)) == HB_TRUST_LOST);
    // ---- a store that will not parse is never read as empty
    check("a store that will not parse is corrupt even with no chain record",
          hb_trust_decide(FACTS(false, false, true, false, false)) == HB_TRUST_CORRUPT);
    check("a store that will not parse is corrupt even with a chain record",
          hb_trust_decide(FACTS(false, false, true, true, false)) == HB_TRUST_CORRUPT);
    check("a store that will not parse is corrupt even when it claims a key",
          hb_trust_decide(FACTS(true, false, true, true, true)) == HB_TRUST_CORRUPT);
    // ---- no card outranks everything: the chain is the authority and it cannot be read
    check("no card outranks first use",
          hb_trust_decide(FACTS(false, true, false, false, false)) == HB_TRUST_NO_CARD);
    check("no card outranks a trusted store",
          hb_trust_decide(FACTS(true, true, false, true, true)) == HB_TRUST_NO_CARD);
    check("no card outranks a corrupt store",
          hb_trust_decide(FACTS(true, false, false, true, true)) == HB_TRUST_NO_CARD);
    check("a null fact set is corrupt, not first use", hb_trust_decide(NULL) == HB_TRUST_CORRUPT);

    // ---- only the two allowed states have no refusal
    check("first use has no refusal sentence", hb_trust_refusal(HB_TRUST_UNPROVISIONED) == NULL);
    check("trusted has no refusal sentence", hb_trust_refusal(HB_TRUST_TRUSTED) == NULL);
    check("loss has a refusal", hb_trust_refusal(HB_TRUST_LOST) != NULL);
    check("corruption has a refusal", hb_trust_refusal(HB_TRUST_CORRUPT) != NULL);
    const char *nocard = hb_trust_refusal(HB_TRUST_NO_CARD);
    check("no card has a refusal", nocard != NULL);
    check("the no-card refusal names the card", nocard && strstr(nocard, "card") != NULL);
    check("the no-card refusal says what to do",
          nocard && strstr(nocard, "insert") != NULL);
    check("the loss refusal names where the fix lives",
          strstr(hb_trust_refusal(HB_TRUST_LOST), "Settings") != NULL);
    check("the corruption refusal names where the fix lives",
          strstr(hb_trust_refusal(HB_TRUST_CORRUPT), "Settings") != NULL);
    check("the corruption refusal says it will not re-learn",
          strstr(hb_trust_refusal(HB_TRUST_CORRUPT), "will not learn a new key") != NULL);

    const char *first = hb_trust_first_use_sentence();
    check("the first-use sentence says the device has never verified a token",
          strstr(first, "never verified a token") != NULL);
    check("the first-use sentence says the key will be trusted from now on",
          strstr(first, "trust this key from now on") != NULL);
    check("the first-use sentence asks for the comparison",
          strstr(first, "Compare the fingerprint") != NULL);

    printf("test_trust: %d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
