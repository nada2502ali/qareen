// deps: ../../components/qareen/src/core/hb_findings.c ../../components/qareen/src/core/hb_detect.c ../../components/qareen/src/core/hb_rsn.c ../tests/stub_log.c
// Q418 closed: every rule the engine can produce is stored, and the counts survive the ring.
//
// The Defense app used to keep four rules and discard the rest at the call site, so five of the seven rules the
// engine could produce then could fire on a real network and the page would say nothing. The table below is the whole
// rule set, and every entry has to come back: a rule this module quietly drops is the same omission one layer down.
#include <stdio.h>
#include <string.h>
#include "hb_findings.h"
#include "hb_detect.h"

static int checks, fails;

static void check(const char *what, bool ok)
{
    checks++;
    if (!ok) { fails++; printf("FAIL %s\n", what); }
}

static hb_finding_t finding(hb_rule_t r, const char *ssid)
{
    hb_finding_t f;
    memset(&f, 0, sizeof f);
    f.rule = r;
    f.sev = HB_SEV_ALERT;
    f.conf = HB_CONF_HIGH;
    f.count = 3;
    f.window_ms = 1000;
    snprintf(f.ssid, sizeof f.ssid, "%s", ssid);
    return f;
}

int main(void)
{
    hb_findings_reset();
    check("a fresh store has no findings", hb_findings_total() == 0);

    /* 1. Every rule in the engine's set is stored. The five that the old filter dropped are the point of the row. */
    const char *names[HB_RULE_COUNT];
    for (int r = 0; r < HB_RULE_COUNT; r++) {
        names[r] = hb_rule_name((hb_rule_t)r);
        hb_finding_t f = finding((hb_rule_t)r, names[r]);
        hb_findings_add(&f, (uint32_t)(1000 + r));
    }
    check("every rule the engine can produce is stored", hb_findings_total() == (uint32_t)HB_RULE_COUNT);
    bool all = true;
    for (int r = 0; r < HB_RULE_COUNT; r++)
        if (hb_findings_count_rule((hb_rule_t)r) != 1) {
            all = false;
            printf("  (rule %s was dropped)\n", names[r]);
        }
    check("each rule has exactly one finding, none filtered out", all);
    /* A number here on purpose: a rule added without this line being looked at is a rule added without anyone
     * checking that the store keeps it. Ten since A3 FAKE AP STORM added its two shapes (2026-12-28): a storm of
     * locally administered addresses and a dense neighbourhood of global ones, which are two rules because a person
     * must not read the second as the first. Eleven since A6 TRACKER WATCH added the one BLE rule (2026-12-31): a
     * tracker signature seen following, which is not an 802.11 rule and does not belong in that table. Twelve since A7
     * SURVEILLANCE WATCH added the camera-signature rule (2027-01-01), which is also not an 802.11 rule: it reads a
     * vendor prefix, a network name or an advertisement, not a frame. */
    check("the count is the number of rules", HB_RULE_COUNT == 12);

    /* 2. The ring is bounded and says so; the counts are not bounded by it. */
    hb_findings_reset();
    for (int i = 0; i < HB_FINDINGS_RING + 5; i++) {
        hb_finding_t f = finding(HB_RULE_DEAUTH, "net");
        f.count = (uint32_t)i;
        hb_findings_add(&f, (uint32_t)i);
    }
    check("the count is exact past the ring", hb_findings_count_rule(HB_RULE_DEAUTH) == HB_FINDINGS_RING + 5);
    check("the drops are counted", hb_findings_dropped() == 5);
    /* The drop is summarised, not silenced: the count plus the window it covered. Without the range a page can say
     * that something was lost and not when, which is the quiet version of dropping it. */
    {
        uint32_t first = 0, last = 0;
        const bool have = hb_findings_dropped_range(&first, &last);
        check("a drop carries the window it covered", have && first == 0 && last == 4);
    }
    hb_finding_t listed[HB_FINDINGS_RING + 4];
    const size_t n = hb_findings_list(listed, sizeof listed / sizeof listed[0]);
    check("the ring holds only what it can", n == HB_FINDINGS_RING);
    check("newest first", n > 0 && listed[0].count == HB_FINDINGS_RING + 4);
    check("and the oldest is the one that made room", n > 0 && listed[n - 1].count == 5);

    /* 3. The latest for a rule is that rule's newest, not the ring's. */
    hb_findings_reset();
    hb_finding_t a = finding(HB_RULE_TWIN_SEC, "first");
    hb_findings_add(&a, 1);
    hb_finding_t b = finding(HB_RULE_DEAUTH, "other");
    hb_findings_add(&b, 2);
    hb_finding_t out;
    check("latest names the rule asked for", hb_findings_latest(HB_RULE_TWIN_SEC, &out) && !strcmp(out.ssid, "first"));
    check("a rule with no finding answers false", !hb_findings_latest(HB_RULE_PROBE, &out));

    printf("test_findings: %d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
