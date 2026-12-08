// Q271: a shed step that changes nothing must not be recorded as a change.
//
// The fit keeps a mask of the items it changed and the next pass restores exactly those. The step used to be
// recorded whenever it ran, so a step whose item was already hidden - the percentage on a device with no
// battery reading, the storage tag with no card, the radio mark with no radio held - put its bit in the mask,
// and the next pass cleared the flag the refresh had set: the item came back on a bar with nothing to say
// about it. These are the four cases the decision has, and the first one is the defect.
// deps: (none)
#include <stdio.h>
#include "../../components/qareen/src/ui/hb_strip_fit.h"

int main(void)
{
    int fails = 0;
    struct { bool compact, hidden, compacted, want; const char *why; } cases[] = {
        { false, true,  false, false, "an item already hidden by state is not changed by hiding it" },
        { false, false, false, true,  "a visible item is changed by hiding it" },
        { true,  false, true,  false, "an item already compacted is not changed by compacting it" },
        { true,  false, false, true,  "a full mark is changed by compacting it" },
        { true,  true,  false, true,  "a hidden mark is still compacted: the two states are separate" },
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        const bool got = hb_strip_step_changes(cases[i].compact, cases[i].hidden, cases[i].compacted);
        if (got != cases[i].want) {
            printf("FAIL: %s - got %d, want %d\n", cases[i].why, (int)got, (int)cases[i].want);
            fails++;
        }
    }
    printf("strip fit: %zu cases, %d failed\n", sizeof cases / sizeof cases[0], fails);
    return fails ? 1 : 0;
}
