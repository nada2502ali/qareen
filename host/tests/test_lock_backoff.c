// deps: (none: the test carries its own vectors)
// The lockout schedule.
//
// Q18: the wait was computed from s_tries and s_tries was cleared on the next
// line, so the shift argument was always zero and every lockout was 30 seconds -
// the doubling, the five shifts and the 900 s cap were unreachable, and a
// four-digit PIN at 30 s per five tries is under 17 hours at the keypad. The
// schedule is a pure function now, and this test holds it to the shape the
// comment promised.
#include <stdio.h>
#include "hb_lock.h"

static int s_pass, s_fail;

static void check(const char *name, bool got, bool want)
{
    if (got == want) s_pass++;
    else { s_fail++; printf("FAIL %s: got %d want %d\n", name, (int)got, (int)want); }
}

/* The expression the old code evaluated, with the argument it actually had:
 * s_tries had just been cleared, so it was always zero. */
static unsigned old_wait(void) { return 30u << 0; }

int main(void)
{
    check("round 0 waits 30 s", hb_lock_backoff_s(0) == 30, true);
    check("round 1 doubles", hb_lock_backoff_s(1) == 60, true);
    check("round 2 doubles", hb_lock_backoff_s(2) == 120, true);
    check("round 3 doubles", hb_lock_backoff_s(3) == 240, true);
    check("round 4 doubles", hb_lock_backoff_s(4) == 480, true);
    check("round 5 caps at 900", hb_lock_backoff_s(5) == 900, true);
    check("round 6 stays at the cap", hb_lock_backoff_s(6) == 900, true);
    check("a large round does not overflow", hb_lock_backoff_s(255) == 900, true);

    // The defect itself: the old expression could only ever produce 30 s, and a
    // schedule that never grows is what the test above refuses.
    check("the old expression was a constant", old_wait() == 30, true);
    check("the second round is not the old wait", hb_lock_backoff_s(1) != old_wait(), true);
    check("every round past the first grows", hb_lock_backoff_s(2) > hb_lock_backoff_s(1), true);

    printf("%d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
