/* hb_evidence.c asks the clock's own module for the date it stamps a record with (hb_sys_date_str), and
 * a suite that links hb_evidence.c therefore needs a definition of it. Linking the real hb_sys.c would
 * drag the board profile, the pin table, the time layer and the radio arbiter into a suite about the
 * shape of a record - test_clock already links all of that and is where the date string's own rule is measured -
 * "an undisciplined clock names no date" and "a synced clock names the pinned date". So this is the one function, and it returns a fixed day: a suite asserting a record's
 * date field gets a known one, and the real function's "YYMMDD or --" rule is not silently re-decided
 * here. Registered in stubs-allowed.txt with its exit condition. */
#include <stddef.h>

const char *hb_sys_date_str(void)
{
    return "260101";
}
