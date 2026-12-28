#pragma once
/* Q877: the record a finding leaves behind. The defence pages show a verdict; this writes it down when it happens, once,
 * with the rule's own name, the reading, the window, the channel and the coverage limit that applies to that rule - a
 * record read a week later has no page beside it to explain what the board cannot hear.
 *
 * The drain runs on the UI thread (a page's poll), never in the radio callback: a flash write there stalls the receiver
 * and drops the frames that follow, which is the one thing a detector must not do. */
#include <stddef.h>
#include <stdint.h>

/* Writes what is waiting, at most HB_FINDING_RECORD_CAP of them, and returns how many were written. */
size_t hb_finding_record_drain(void);
/* How many findings are waiting to be written. Re-arms itself if the findings were reset, so a reset cannot stop the
 * records without saying so. */
size_t hb_finding_record_pending(void);
/* The sentence a page shows about the records it is writing: sealed, or unsealed with the reason. Empty before any
 * record exists. */
const char *hb_finding_record_state(void);
