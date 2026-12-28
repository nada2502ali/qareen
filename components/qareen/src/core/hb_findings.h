#pragma once
/* Q418 closed: the findings the rule engine produces, stored instead of filtered.
 *
 * The Defense app asked the engine for findings and kept four rules, discarding the rest at the call site, and it
 * kept no finding at all: the page drew counters it maintained itself. A device that sells honest records cannot
 * answer "what has this radio seen" with four counters and a heading that says it detects.
 *
 * Two things live here, and they answer different questions:
 *   the counts, one per rule, exact and unbounded - how many times each rule has fired in this session;
 *   the ring, bounded and small - the most recent findings in full, so the page can name a network and a time.
 * A ring that dropped a finding still counts it: a count is a fact, and losing the detail is a different fact that
 * the drop counter states.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "hb_detect.h"

/* Small on purpose: this is a 170 px page on a board with a few hundred KB of RAM, and the detail is for the
 * person in front of it, not an archive. The chain is where a record goes. */
#define HB_FINDINGS_RING 12

void hb_findings_reset(void);

/* Store one finding. False when the ring was full and the oldest entry made room: the count for its rule still
 * moves, and the drop counter says the detail is gone. */
bool hb_findings_add(const hb_finding_t *f, uint32_t ts_ms);

/* How many times this rule has fired since the reset. Exact, whatever the ring did. */
uint32_t hb_findings_count_rule(hb_rule_t r);
uint32_t hb_findings_total(void);
/* Findings whose detail the ring could not keep. */
uint32_t hb_findings_dropped(void);

/* The window those dropped findings covered, in the timestamps the caller passed. False when nothing was dropped.
 * A page that says "N dropped" without the window tells a person something was lost and not when, which is the
 * quieter version of the same silence the ring exists to avoid. */
bool hb_findings_dropped_range(uint32_t *first_ms, uint32_t *last_ms);

/* Newest first. A short buffer lists what fits; it is not an error and it does not overrun. */
size_t hb_findings_list(hb_finding_t *out, size_t max);

/* The newest finding for one rule, or false when that rule has none. */
bool hb_findings_latest(hb_rule_t r, hb_finding_t *out);
/* Q877: the newest sequence, and the findings after one - oldest first, with their timestamps. The record writer reads
 * what it has not written yet through these two rather than keeping a second list of what it has. */
uint32_t hb_findings_seq(void);
size_t hb_findings_since(uint32_t after, hb_finding_t *out, uint32_t *ts_out, size_t max);
