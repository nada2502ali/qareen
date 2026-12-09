#pragma once
#include "hb_types.h"

/* Q384 closed: something the boot could not open. A flag nobody reads is the defect this exists to avoid, so the
 * reader is the boot screen: its READY line becomes this sentence, in the alert colour, at the moment the
 * device boots - which is the only moment an operator can act on it. */
void hb_boot_fault_note(const char *what, const char *lost, hb_result_t r);
/* Q393: the line the boot screen draws, measured to fit a 158 px row on the 170 px boards. The long note is
 * what the log carries; the headline is what the glass can hold. */
void hb_boot_fault_headline(const char *h);
const char *hb_boot_fault_headline_get(void);
const char *hb_boot_fault(void);          /* "" when the boot opened everything it needed */
hb_result_t hb_boot_fault_result(void);   /* HB_OK when there was no fault */
