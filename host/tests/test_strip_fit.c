// a closed finding: what a shed step should do, in every combination of the states it can meet.
//
// The fit keeps a mask of the items it changed and the next pass restores exactly those. A step recorded whenever it
// ran put its bit in the mask even when its item was already hidden - the percentage on a device with no battery
// reading, the storage tag with no card, the radio mark with no radio held - and the next pass cleared the flag the
// refresh had set: the item came back on a bar with nothing to say about it.
//
// The first fix only asked whether the item was already compacted, so the compact step still ran on an item the state
// had hidden and the owner label came back at the final full-width refit. The decision has four answers now, not two,
// and the two rows that would have caught the compact case are the fifth and sixth below.
// deps: (none)
#include <stdio.h>
#include "../../components/qareen/src/ui/hb_strip_fit.h"

int main(void)
{
    int fails = 0;
    struct { bool compact, hidden, compacted; hb_strip_action_t want; const char *why; } cases[] = {
        { false, true,  false, HB_STRIP_DO_NONE,      "an item hidden by state is skipped, not hidden again" },
        { false, false, false, HB_STRIP_DO_HIDE,      "a visible item is hidden by the step" },
        { true,  false, true,  HB_STRIP_DO_NONE,      "an item already compacted is left alone" },
        { true,  false, false, HB_STRIP_DO_COMPACT,   "a full mark is compacted" },
        { true,  true,  false, HB_STRIP_DO_NONE,      "a hidden mark is not compacted: shedding it frees no width" },
        { true,  true,  true,  HB_STRIP_DO_UNCOMPACT, "a hidden mark carrying a stale compact has it undone" },
        { false, true,  true,  HB_STRIP_DO_UNCOMPACT, "a hidden item carrying a stale compact has it undone" },
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        const hb_strip_action_t got = hb_strip_step_action(cases[i].compact, cases[i].hidden, cases[i].compacted);
        if (got != cases[i].want) {
            printf("FAIL: %s - got %d, want %d\n", cases[i].why, (int)got, (int)cases[i].want);
            fails++;
        }
    }
    /* Q282 closed: the missing-item line is said once per step, and the mask it sets is the number a frame check
     * refuses on. A second pass over the same broken bar must not say it again, and must not add to the count. */
    unsigned mask = 0;
    if (!hb_strip_first_report(&mask, 1u << 2)) {
        printf("FAIL: the first report of a missing item was suppressed\n");
        fails++;
    }
    if (hb_strip_first_report(&mask, 1u << 2)) {
        printf("FAIL: the same missing item was reported twice\n");
        fails++;
    }
    if (!hb_strip_first_report(&mask, 1u << 3)) {
        printf("FAIL: a second missing item was suppressed by the first\n");
        fails++;
    }
    if (hb_strip_bits(mask) != 2) {
        printf("FAIL: %u missing steps counted, want 2\n", hb_strip_bits(mask));
        fails++;
    }
    printf("strip fit: %zu cases, %d failed\n", sizeof cases / sizeof cases[0], fails);
    return fails ? 1 : 0;
}
