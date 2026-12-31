#pragma once
/* A6: the tracker families, and the "is something following me" question answered from what the advertisements said.
 *
 * The detector is in core so it can be read against a host fixture without a radio: it takes sightings, not a HAL, and
 * it holds no state the page does not show. Two things live here and they answer different questions:
 *   the classifier - which family, if any, this advertisement belongs to, and how sure that is;
 *   the history - one row per family seen since the page opened, and whether that row has met the alert condition.
 *
 * The history is RAM only and is cleared when the page opens. A file of the trackers that followed someone is not
 * something this unit writes; the record it writes is the finding, through hb_findings.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "hb_ble_adv.h"
#include "hb_detect.h"

typedef enum {
    HB_TRACK_FAMILY_NONE = 0,
    HB_TRACK_APPLE_FINDMY,     /* company 0x004C, payload type 0x12: the Find My network's tag payload */
    HB_TRACK_SAMSUNG_SMARTTAG, /* service UUID 0xFD5A */
    HB_TRACK_GOOGLE_FINDMY,    /* service UUID 0xFEAA, advertised as service data */
    HB_TRACK_TILE,             /* service UUID 0xFEED or 0xFEEC */
    HB_TRACK_FAMILY_COUNT
} hb_track_family_t;

/* The alert condition, and every number in it is on the page beside the sentence it produces. Three detections is the
 * literature's floor for "this is following you" rather than "this is nearby"; thirty minutes is longer than a
 * passer-by's transit; eight dB between the first and the last sighting is a change in distance a person can see, and
 * less than that is a body in the way. */
#define HB_TRACK_MIN_DETECTIONS 3
#define HB_TRACK_MIN_SPAN_MS (30u * 60u * 1000u)
#define HB_TRACK_MIN_RSSI_CHANGE 8

typedef struct {
    hb_ble_adv_t adv;
    uint8_t addr[6];
    int8_t rssi;
} hb_track_sighting_t;

/* Which family this advertisement belongs to. Only what identifies the family matches: a company identifier on its own
 * is not a tracker (an iPhone advertises Apple's identifier with type 0x10, and a Samsung phone advertises Samsung's),
 * so a bare identifier classifies as none and the page does not draw it. */
hb_track_family_t hb_tracker_classify(const hb_ble_adv_t *adv);

typedef struct {
    hb_track_family_t family;
    hb_conf_t conf;
    uint32_t first_ms;
    uint32_t last_ms;
    uint16_t detections;
    int8_t rssi_first;
    int8_t rssi_last;
    int8_t rssi_min;
    int8_t rssi_max;
    uint8_t addrs;          /* how many distinct addresses carried this signature */
    uint8_t last_addr[6];
    bool alerting;
} hb_track_row_t;

/* Rows the page can hold. A page that showed more than this would be a log, and a log of what followed someone is the
 * thing this unit refuses to keep. */
#define HB_TRACK_ROWS 6

void hb_tracker_reset(void);

/* Record one scan. Sightings that classify as no family are ignored; the same family seen again updates its row
 * whether or not the address rotated, which is the point - these families rotate their address by design. Returns how
 * many rows are alerting after the scan, and sets *newly to the number that crossed the condition on this scan, so the
 * page can alert once rather than once a scan. */
size_t hb_tracker_ingest(const hb_track_sighting_t *s, size_t n, uint32_t now_ms, size_t *newly);

/* The rows, oldest first. */
size_t hb_tracker_rows(hb_track_row_t *out, size_t max);

const char *hb_tracker_family_name(hb_track_family_t f);

/* What the alert means, in the page's own words: the advertisement, not the intent. */
const char *hb_tracker_family_note(hb_track_family_t f);
