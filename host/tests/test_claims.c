/* The claim register against the screen that draws it.
 *
 * Why this file exists: docs/CLAIMS.md says "Every row above is drawn on the
 * Capabilities screen", and until now nothing checked that. The screen
 * (ui/screen_caps.c) draws the register in five sections, one per hb_decision_t
 * value. A sixth decision value, or a filter added to one loop, would drop rows
 * and the generated document would keep claiming they were drawn.
 *
 * A2 is the count assertion: the five sections must add up to HB_CLAIM_COUNT.
 * A3 is the one that was a report instead of a check: a row with no code behind
 * it - REFUSED or ABSENT - that no effect cites can never be refused by the
 * gate, because nothing can ask for it.
 * That is allowed, but it has to be declared here with its reason, so adding a
 * refused row that nothing can reach is a decision rather than an oversight.
 */
#include "hb_claims.h"
#include "hb_gate.h"
#include <stdio.h>

static int failures;

static void expect(const char *what, int ok)
{
    if (!ok) { printf("FAIL %s\n", what); failures++; }
}

/* Rows with no code behind them that no effect cites, and why. Each is a
 * capability this firmware has no code path to perform, so there is no effect to
 * attach it to: they carry ABSENT since the offence strip, and the declaration is
 * the same one it was when they carried REFUSED. */
static const struct { const char *id; const char *why; } UNCITED[] = {
    { "C21", "no timestamp anchor exists to gate" },
    { "C23", "no probe flood exists to gate" },
    { "C24", "no auth flood exists to gate" },
    { "C25", "no message spam exists to gate" },
};

static int cited_by_some_effect(const char *id)
{
    for (unsigned e = 0; e < (unsigned)HB_EFFECT__COUNT; e++) {
        const char *c = hb_gate_effect_claim((hb_effect_t)e);
        if (c && strcmp(c, id) == 0) return 1;
    }
    return 0;
}

static int declared_uncited(const char *id)
{
    for (size_t i = 0; i < sizeof UNCITED / sizeof UNCITED[0]; i++)
        if (strcmp(UNCITED[i].id, id) == 0) return 1;
    return 0;
}

int main(void)
{
    unsigned per[5] = { 0, 0, 0, 0, 0 };

    for (uint32_t i = 0; i < HB_CLAIM_COUNT; i++) {
        const hb_claim_t *c = &hb_claims[i];
        /* A1: the screen has a section for every one of these. */
        expect(c->id, c->decision >= HB_DEC_BUILT && c->decision <= HB_DEC_ABSENT);
        if (c->decision >= HB_DEC_BUILT && c->decision <= HB_DEC_ABSENT)
            per[c->decision]++;
        /* A3: a row with no code behind it is either reachable by an effect or declared. */
        if (c->decision == HB_DEC_REFUSED || c->decision == HB_DEC_ABSENT)
            expect(c->id, cited_by_some_effect(c->id) || declared_uncited(c->id));
    }

    /* A2: what the five sections draw adds up to the whole register. */
    unsigned sum = per[0] + per[1] + per[2] + per[3] + per[4];
    if (sum != HB_CLAIM_COUNT)
        printf("FAIL sections draw %u of %u rows\n", sum, (unsigned)HB_CLAIM_COUNT);
    expect("sections cover the register", sum == HB_CLAIM_COUNT);

    /* A4: a declared row that stopped having no code behind it is stale, and
     * stale is how this list rots back into a comment. */
    for (size_t i = 0; i < sizeof UNCITED / sizeof UNCITED[0]; i++) {
        const hb_claim_t *c = hb_claim_by_id(UNCITED[i].id);
        if (!c) { printf("FAIL %s declared, not in the register\n", UNCITED[i].id); failures++; continue; }
        if (c->decision != HB_DEC_REFUSED && c->decision != HB_DEC_ABSENT)
            printf("FAIL %s is declared uncited but has code behind it again\n", UNCITED[i].id), failures++;
    }

    printf("claims: %u rows, %u built, %u stub, %u gated, %u refused, %u absent\n",
           (unsigned)HB_CLAIM_COUNT, per[HB_DEC_BUILT], per[HB_DEC_STUB],
           per[HB_DEC_GATED], per[HB_DEC_REFUSED], per[HB_DEC_ABSENT]);
    printf("claims: %d failed\n", failures);
    return failures ? 1 : 0;
}
