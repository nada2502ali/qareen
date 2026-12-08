#include "hb_bootfault.h"
#include <stdio.h>

/* One note, not a list: the boot either opened its stores or it did not, and a screen line is one line. The
 * sentence names what was lost rather than which call failed - "NVS would not open" tells an operator nothing
 * they can act on, "the console PIN, the grants, the case identity and the record count" tells them what to
 * expect and what to set up again. */
static char s_note[160];
static hb_result_t s_result;

void hb_boot_fault_note(const char *what, const char *lost, hb_result_t r)
{
    if (r == HB_OK) return;
    s_result = r;
    snprintf(s_note, sizeof s_note, "%s did not open: %s - this boot is using defaults",
             (what && what[0]) ? what : "a store",
             (lost && lost[0]) ? lost : "settings");
}

/* Q393: the long sentence is 756 px of text in a 158 px row on the 170 px boards, so the operator read "the
 * settings store did no" and never learned what was lost. The headline is what the row can hold; the sentence
 * stays in the log, where length costs nothing. */
static char s_headline[64];
void hb_boot_fault_headline(const char *h) { snprintf(s_headline, sizeof s_headline, "%s", h ? h : ""); }
const char *hb_boot_fault_headline_get(void) { return s_headline; }

const char *hb_boot_fault(void) { return s_note; }
hb_result_t hb_boot_fault_result(void) { return s_result; }
