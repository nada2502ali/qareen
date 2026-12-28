/* Q418 closed: see hb_findings.h. No allocation, no LVGL, no clock of its own: the caller passes the timestamp it uses for
 * the frames it fed, so a host suite and the device window on the same unit. */
#include "hb_findings.h"
#include <string.h>

typedef struct {
    hb_finding_t f;
    uint32_t ts_ms;
    /* Q877: the order a finding arrived in, so the record writer can tell which ones it has already written without a
     * second table. Monotone across a reset-free life and zeroed with everything else on a reset. */
    uint32_t seq;
} entry_t;

static entry_t s_ring[HB_FINDINGS_RING];
static size_t s_head;        /* next write */
static size_t s_len;
static uint32_t s_per_rule[HB_RULE_COUNT];
static uint32_t s_total;
static uint32_t s_seq;
static uint32_t s_dropped;
/* The window the dropped detail covered. A count alone says "something was lost"; the range says when, which is the
 * difference between a summary and a silence. Both are the caller's timestamps, the same unit the ring stores. */
static uint32_t s_drop_first_ms, s_drop_last_ms;

void hb_findings_reset(void)
{
    memset(s_ring, 0, sizeof s_ring);
    memset(s_per_rule, 0, sizeof s_per_rule);
    s_head = s_len = 0;
    s_total = s_dropped = 0;
    s_seq = 0;
    s_drop_first_ms = s_drop_last_ms = 0;
}

bool hb_findings_add(const hb_finding_t *f, uint32_t ts_ms)
{
    if (!f) return true;
    if ((unsigned)f->rule >= (unsigned)HB_RULE_COUNT) return true;
    /* The count first, because it is the fact that survives the ring: a rule that fires more often than the ring
     * can hold is exactly the rule a person needs a count for. */
    s_per_rule[f->rule]++;
    s_total++;
    bool kept = true;
    if (s_len == HB_FINDINGS_RING) {
        /* The next write lands on the oldest entry, which is what makes room: the head does not move first, or the
         * ring would skip a slot and lose the newest finding instead of the oldest. */
        const entry_t *old = &s_ring[s_head];
        if (s_dropped == 0) s_drop_first_ms = old->ts_ms;
        s_drop_last_ms = old->ts_ms;
        s_dropped++;
        kept = false;
        s_len--;
    }
    s_ring[s_head].f = *f;
    s_ring[s_head].ts_ms = ts_ms;
    s_ring[s_head].seq = ++s_seq;
    s_head = (s_head + 1) % HB_FINDINGS_RING;
    if (s_len < HB_FINDINGS_RING) s_len++;
    return kept;
}

uint32_t hb_findings_count_rule(hb_rule_t r)
{
    if ((unsigned)r >= (unsigned)HB_RULE_COUNT) return 0;
    return s_per_rule[r];
}

uint32_t hb_findings_total(void) { return s_total; }
bool hb_findings_dropped_range(uint32_t *first_ms, uint32_t *last_ms)
{
    if (s_dropped == 0) return false;
    if (first_ms) *first_ms = s_drop_first_ms;
    if (last_ms) *last_ms = s_drop_last_ms;
    return true;
}

uint32_t hb_findings_dropped(void) { return s_dropped; }

size_t hb_findings_list(hb_finding_t *out, size_t max)
{
    if (!out || max == 0) return 0;
    size_t n = 0;
    for (size_t i = 0; i < s_len && n < max; i++) {
        const size_t at = (s_head + HB_FINDINGS_RING - 1 - i) % HB_FINDINGS_RING;
        out[n++] = s_ring[at].f;
    }
    return n;
}

bool hb_findings_latest(hb_rule_t r, hb_finding_t *out)
{
    for (size_t i = 0; i < s_len; i++) {
        const size_t at = (s_head + HB_FINDINGS_RING - 1 - i) % HB_FINDINGS_RING;
        if (s_ring[at].f.rule == r) {
            if (out) *out = s_ring[at].f;
            return true;
        }
    }
    return false;
}

uint32_t hb_findings_seq(void) { return s_seq; }

size_t hb_findings_since(uint32_t after, hb_finding_t *out, uint32_t *ts_out, size_t max)
{
    if (!out || max == 0) return 0;
    size_t n = 0;
    /* Oldest first: the ring is walked from its oldest live entry to its newest, so a record's order is the order the
     * findings happened in, not the order the ring happens to hold them. */
    for (size_t i = s_len; i > 0 && n < max; i--) {
        const size_t at = (s_head + HB_FINDINGS_RING - i) % HB_FINDINGS_RING;
        if (s_ring[at].seq <= after) continue;
        out[n] = s_ring[at].f;
        if (ts_out) ts_out[n] = s_ring[at].ts_ms;
        n++;
    }
    return n;
}
