// deps: ../../components/qareen/src/core/hb_bootfault.c
// Q384: hb_config_init()'s result was discarded by qareen_start(), so a device whose settings store would not
// open booted with no console PIN, no grants, no case identity and no record count, and said nothing anywhere.
// The flag this suite measures is what the boot screen's READY line reads. The wiring in qareen.c is
// compile-verified: qareen_start() needs the whole device, so no host suite can call it.
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include "hb_bootfault.h"

static int s_pass, s_fail;
static void check(const char *what, bool ok)
{
    if (ok) s_pass++;
    else { s_fail++; printf("  FAIL %s\n", what); }
}

int main(void)
{
    check("a boot that opened everything leaves no note", hb_boot_fault()[0] == '\0');
    check("and its result is OK", hb_boot_fault_result() == HB_OK);

    /* The note a person reads says what was lost, not which call failed. */
    hb_boot_fault_note("the settings store",
                       "the console PIN, the grants, the case identity and the record count", HB_ERR);
    const char *n = hb_boot_fault();
    printf("  note: %s\n", n);
    check("the note names the store", strstr(n, "settings store") != NULL);
    check("the note names the console PIN", strstr(n, "console PIN") != NULL);
    check("the note names the grants", strstr(n, "grants") != NULL);
    check("the note names the case identity", strstr(n, "case identity") != NULL);
    check("the note says the boot is using defaults", strstr(n, "defaults") != NULL);
    check("the result is the one the store returned", hb_boot_fault_result() == HB_ERR);

    /* Q393: the boot screen draws the headline, which has to fit a 158 px row on a 170 px board. */
    hb_boot_fault_headline("SETTINGS LOST: PIN + 3");
    printf("  headline: %s (%zu chars)\n", hb_boot_fault_headline_get(), strlen(hb_boot_fault_headline_get()));
    check("the headline is short enough for a 158 px row", strlen(hb_boot_fault_headline_get()) <= 24);
    check("the headline names what was lost", strstr(hb_boot_fault_headline_get(), "SETTINGS LOST") != NULL &&
          strstr(hb_boot_fault_headline_get(), "PIN") != NULL);
    check("the long sentence is still the log's, not the row's", strlen(hb_boot_fault()) > 40);

    /* A later successful note must not clear a real one: the boot asks once, and a caller that reports success
     * afterwards has not repaired the store. */
    hb_boot_fault_note("the settings store", "everything", HB_OK);
    check("a success after a fault does not erase the fault", hb_boot_fault()[0] != '\0');

    printf("test_bootfault: %d checks, %d failures\n", s_pass + s_fail, s_fail);
    return s_fail ? 1 : 0;
}
