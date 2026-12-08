// Passive anomalous-C2 / reverse-shell-pattern detection over metadata
// summaries. Honest scope: an ESP32 passive monitor sees connection and DNS
// metadata summaries fed to it, never payloads. A verdict is "this pattern
// is anomalous", never "this host is compromised". No offensive capability.
#ifndef HB_C2DETECT_H
#define HB_C2DETECT_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint32_t window_ms;
    uint32_t sessions;            // outbound sessions in window
    uint32_t distinct_dst;        // distinct destinations
    uint32_t beacon_intervals;    // repeated near-periodic contacts observed
    uint32_t beacon_jitter_pct;   // interval jitter; low = clockwork
    uint32_t dns_queries;
    uint32_t dns_long_labels;     // labels > 40 chars (tunnelling shape)
    uint32_t dns_high_entropy;    // labels scored high-entropy by caller
    uint32_t rare_port_sessions;  // sessions to uncommon ports
    uint32_t long_sessions;       // sessions held open > 10 min
    uint64_t bytes_out, bytes_in;
} hb_c2_metrics_t;

typedef enum { HB_C2_QUIET=0, HB_C2_WATCH, HB_C2_ANOMALOUS, HB_C2_UNKNOWN } hb_c2_class_t;
typedef struct {
    hb_c2_class_t cls;
    uint8_t score;                // 0..100 anomaly score
    char reason[80];
    char caveat[64];
} hb_c2_finding_t;

hb_c2_finding_t hb_c2_classify(const hb_c2_metrics_t *m);
const char *hb_c2_class_name(hb_c2_class_t c);
#endif
