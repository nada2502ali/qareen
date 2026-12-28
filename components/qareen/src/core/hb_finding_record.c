#include "hb_finding_record.h"
#include "hb_findings.h"
#include "hb_evidence.h"
#include "hb_detect.h"
#include <stdio.h>
#include <string.h>

/* One drain writes at most this many, so a storm that fires several rules in one window cannot hold the UI thread while
 * the card takes the records. What is over the cap is reported by hb_finding_record_pending() and written next time -
 * a bound, not a filter. */
#define HB_FINDING_RECORD_CAP 8

static uint32_t s_written;      /* the newest sequence already written */
static char s_state[128];

size_t hb_finding_record_pending(void)
{
    /* A findings reset takes the sequence back to zero, and a writer that kept its own high-water mark would then wait
     * for a sequence that will not come again - the records would stop and nothing would say so. Re-armed here, which
     * is why there is no reset function for a caller to forget. */
    const uint32_t seq = hb_findings_seq();
    if (seq < s_written) s_written = 0;
    return (size_t)(seq - s_written);
}

/* The coverage limit that applies to a rule, in the record's own words. A record read a week later has no page beside it
 * to explain what this board cannot hear, so the record says it. */
static const char *coverage_for(hb_rule_t r, uint8_t chan, char *buf, size_t cap)
{
    switch (r) {
    case HB_RULE_DEAUTH:
        snprintf(buf, cap, "2.4 GHz only, listened on channel %u", (unsigned)chan);
        break;
    case HB_RULE_TWIN_BSSID:
    case HB_RULE_TWIN_SEC:
    case HB_RULE_TWIN_BASELINE:
    case HB_RULE_TWIN_MANY_SSID:
        snprintf(buf, cap, "2.4 GHz only: a twin on 5 GHz is invisible to this board, heard on channel %u", (unsigned)chan);
        break;
    case HB_RULE_STORM:
    case HB_RULE_STORM_DENSE:
        snprintf(buf, cap, "2.4 GHz only: a storm on 5 GHz is invisible to this board, heard on channel %u", (unsigned)chan);
        break;
    default:
        snprintf(buf, cap, "2.4 GHz only, heard on channel %u", (unsigned)chan);
        break;
    }
    return buf;
}

size_t hb_finding_record_drain(void)
{
    (void)hb_finding_record_pending();   /* re-arms after a findings reset before anything is read */
    hb_finding_t batch[HB_FINDING_RECORD_CAP];
    uint32_t ts[HB_FINDING_RECORD_CAP];
    const size_t n = hb_findings_since(s_written, batch, ts, HB_FINDING_RECORD_CAP);
    size_t wrote = 0;
    for (size_t i = 0; i < n; i++) {
        char cov[128], line[320], name[32];
        coverage_for(batch[i].rule, batch[i].chan, cov, sizeof cov);
        snprintf(line, sizeof line,
                 "rule=%s reading=count %u window %u ms chan %u bssid=%02x:%02x:%02x:%02x:%02x:%02x ssid=\"%s\" "
                 "coverage=%s at %u ms\n",
                 hb_rule_name(batch[i].rule), (unsigned)batch[i].count, (unsigned)batch[i].window_ms,
                 (unsigned)batch[i].chan,
                 batch[i].bssid[0], batch[i].bssid[1], batch[i].bssid[2],
                 batch[i].bssid[3], batch[i].bssid[4], batch[i].bssid[5],
                 batch[i].ssid, cov, (unsigned)ts[i]);
        snprintf(name, sizeof name, "finding-%lu.txt", (unsigned long)(s_written + i + 1));
        char sha[65];
        const hb_result_t r = hb_evidence_write(name, line, strlen(line), "detect", sha, sizeof sha);
        if (r != HB_OK) {
            /* The record that failed is not marked written: the next drain tries it again rather than losing it. */
            snprintf(s_state, sizeof s_state, "records stopped: %s", hb_result_name(r));
            return wrote;
        }
        s_written++;
        wrote++;
    }
    if (hb_evidence_sealing()) snprintf(s_state, sizeof s_state, "records are sealed");
    else snprintf(s_state, sizeof s_state, "records are unsealed: no key yet");
    return wrote;
}

const char *hb_finding_record_state(void) { return s_state; }
