#pragma once
#include "hb_types.h"

/* Q384: something the boot could not open. A flag nobody reads is the defect this exists to avoid, so the
 * reader is the boot screen: its READY line becomes this sentence, in the alert colour, at the moment the
 * device boots - which is the only moment an operator can act on it. */
void hb_boot_fault_note(const char *what, const char *lost, hb_result_t r);
const char *hb_boot_fault(void);          /* "" when the boot opened everything it needed */
hb_result_t hb_boot_fault_result(void);   /* HB_OK when there was no fault */
