// deps: ../../components/qareen/src/core/hb_finding_record.c ../../components/qareen/src/core/hb_findings.c ../../components/qareen/src/core/hb_detect.c ../../components/qareen/src/core/hb_rsn.c ../tests/stub_log.c
// Q877: a finding is written down when it happens, once, with what was seen and what could not be seen.
//
// The two defence design documents said this was happening and nothing called the writer. These four sentences make it
// real, and each one can fail alone:
//
//   1. a finding that reaches the ring reaches the record, carrying its rule's own name
//   2. the record carries the coverage limit that applies to that rule, because a record read a week later has no page
//      to explain that this board cannot hear 5 GHz
//   3. a drained finding is not written twice
//   4. the per-drain cap is a bound that is reported, not a filter that is silent
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include "hb_findings.h"
#include "hb_finding_record.h"
#include "hb_evidence.h"

static int s_pass, s_fail;
static void check(const char *what, bool ok)
{
    if (ok) s_pass++;
    else { s_fail++; printf("  FAIL %s\n", what); }
}

/* The writer is stubbed and captured: this suite is about what a record says, not about the card. The stub is also
 * the only way to read the text the writer produced, which is the thing the two design documents promised. */
static char s_last[512];
static int s_writes;
hb_result_t hb_evidence_write(const char *name, const void *data, size_t len, const char *source,
                             char *out_sha, size_t sha_len)
{
    (void)name; (void)source;
    const size_t n = len < sizeof s_last - 1 ? len : sizeof s_last - 1;
    memcpy(s_last, data, n);
    s_last[n] = 0;
    s_writes++;
    if (out_sha && sha_len > 1) { out_sha[0] = '0'; out_sha[1] = 0; }
    return HB_OK;
}
bool hb_evidence_sealing(void) { return false; }

static void finding(hb_finding_t *f, hb_rule_t rule, uint8_t chan, const char *ssid)
{
    memset(f, 0, sizeof(*f));
    f->rule = rule;
    f->sev = HB_SEV_ALERT;
    f->conf = HB_CONF_MEDIUM;
    f->count = 14;
    f->window_ms = 20000;
    f->chan = chan;
    memset(f->bssid, 0x3c, 6);
    snprintf(f->ssid, sizeof f->ssid, "%s", ssid);
}

int main(void)
{
    hb_findings_reset();
    s_writes = 0;

    /* 1. A finding reaches the record, with its rule's own name. */
    hb_finding_t f;
    finding(&f, HB_RULE_DEAUTH, 6, "MYNET");
    hb_findings_add(&f, 1000);
    const size_t wrote = hb_finding_record_drain();
    check("a finding reaches the record", wrote == 1 && s_writes == 1);
    check("the record carries the rule's own name", strstr(s_last, hb_rule_name(HB_RULE_DEAUTH)) != NULL);

    /* 2. The coverage limit that applies to that rule is in the record, not only on the page. */
    check("the deauth record carries its coverage", strstr(s_last, "2.4 GHz") != NULL);
    s_writes = 0;
    finding(&f, HB_RULE_TWIN_SEC, 11, "MYNET");
    hb_findings_add(&f, 2000);
    hb_finding_record_drain();
    check("the twin record carries the 5 GHz limit", strstr(s_last, "5 GHz") != NULL);
    check("the twin record carries the channel it was heard on", strstr(s_last, "11") != NULL);

    /* 3. Once, not every drain. */
    s_writes = 0;
    hb_finding_record_drain();
    hb_finding_record_drain();
    check("a drained finding is not written twice", s_writes == 0);

    /* 4. The cap bounds one drain and reports the rest. */
    hb_findings_reset();
    s_writes = 0;
    for (int i = 0; i < 20; i++) {
        finding(&f, HB_RULE_STORM, 1, "storm");
        hb_findings_add(&f, 3000u + (uint32_t)i);
    }
    /* The count is taken from the writer's own pending, not from a number the test remembers: the findings ring may
     * carry a finding from an earlier section, and a test that assumes an empty ring is a test that measures its own
     * assumption. */
    const size_t before = hb_finding_record_pending();
    const size_t first = hb_finding_record_drain();
    check("the cap bounds one drain", first == 8 && s_writes == 8);
    check("the rest are reported, not dropped", hb_finding_record_pending() == before - 8);
    size_t rest = 0;
    while (hb_finding_record_drain() > 0) rest += 1;
    check("the next drains write the rest", hb_finding_record_pending() == 0);

    printf("test_finding_record: %d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
