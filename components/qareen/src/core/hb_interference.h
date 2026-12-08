// Passive interference diagnosis: pure classification over RX metrics.
// A verdict states what one radio heard in one window. It never claims
// intent, and it never transmits: jamming stays refused (C18), this is
// the mirror that notices it.
#ifndef HB_INTERFERENCE_H
#define HB_INTERFERENCE_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint32_t window_ms;
    int16_t noise_dbm;          // measured noise floor, 0 = not measured
    uint8_t occupancy_pct;      // channel busy fraction 0..100, 255 = unknown
    uint32_t frames;            // decodable frames heard
    uint32_t fcs_errors;        // frames failing FCS, if HAL exposes them
    uint32_t deauths;           // deauth/disassoc frames heard
    uint32_t beacons_expected;  // beacons expected from known BSSIDs
    uint32_t beacons_heard;
    uint16_t chan;
} hb_interference_metrics_t;

typedef enum {
    HB_INTF_QUIET = 0,
    HB_INTF_CONGESTION,
    HB_INTF_LIKELY_JAMMING,
    HB_INTF_DEAUTH_ATTACK,
    HB_INTF_UNKNOWN,
} hb_interference_class_t;

typedef struct {
    hb_interference_class_t cls;
    uint8_t confidence_pct;
    uint16_t chan;
    char reason[64];
} hb_interference_finding_t;

/* Retained findings, newest ring like hb_detect: diagnosis is kept, not
 * discarded when the caller returns. */
#define HB_INTF_RETAINED 8
hb_interference_finding_t hb_interference_classify(const hb_interference_metrics_t *m);
size_t hb_interference_retained(hb_interference_finding_t *out, size_t max);
uint32_t hb_interference_total(void);
void hb_interference_reset(void);
const char *hb_interference_class_name(hb_interference_class_t c);
/* Bounded text form for console/evidence, same contract as findings format. */
size_t hb_interference_format(char *out, size_t cap);
#endif
