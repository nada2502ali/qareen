#include "hb_tracker.h"

#include <string.h>

/* The vendor identifiers, from the advertisement formats the survey names. They are numbers a device sends, not
 * numbers this tree assigns. */
#define APPLE_COMPANY_ID 0x004C
#define APPLE_FINDMY_TYPE 0x12
#define SAMSUNG_SMARTTAG_UUID 0xFD5A
#define GOOGLE_FINDMY_UUID 0xFEAA
#define TILE_UUID_A 0xFEED
#define TILE_UUID_B 0xFEEC

static hb_track_row_t s_rows[HB_TRACK_ROWS];
static size_t s_nrows;

static bool has_service(const hb_ble_adv_t *adv, uint16_t uuid)
{
    for (uint8_t i = 0; i < adv->n_services; i++)
        if (adv->services[i] == uuid) return true;
    return false;
}

hb_track_family_t hb_tracker_classify(const hb_ble_adv_t *adv)
{
    if (!adv) return HB_TRACK_FAMILY_NONE;
    /* Apple: the company identifier alone is every iPhone in the room. The Find My payload type is what makes the
     * advertisement a tag's, so the type is part of the match and an Apple device without it classifies as none. */
    if (adv->has_company && adv->company_id == APPLE_COMPANY_ID && adv->apple_type == APPLE_FINDMY_TYPE)
        return HB_TRACK_APPLE_FINDMY;
    if (has_service(adv, SAMSUNG_SMARTTAG_UUID)) return HB_TRACK_SAMSUNG_SMARTTAG;
    if (has_service(adv, GOOGLE_FINDMY_UUID)) return HB_TRACK_GOOGLE_FINDMY;
    if (has_service(adv, TILE_UUID_A) || has_service(adv, TILE_UUID_B)) return HB_TRACK_TILE;
    return HB_TRACK_FAMILY_NONE;
}

void hb_tracker_reset(void)
{
    memset(s_rows, 0, sizeof s_rows);
    s_nrows = 0;
}

static int abs8(int v) { return v < 0 ? -v : v; }

static bool condition_met(const hb_track_row_t *r)
{
    return r->detections >= HB_TRACK_MIN_DETECTIONS &&
           (uint32_t)(r->last_ms - r->first_ms) >= HB_TRACK_MIN_SPAN_MS &&
           abs8((int)r->rssi_last - (int)r->rssi_first) >= HB_TRACK_MIN_RSSI_CHANGE;
}

size_t hb_tracker_ingest(const hb_track_sighting_t *s, size_t n, uint32_t now_ms, size_t *newly)
{
    size_t alerting = 0, crossed = 0;
    if (newly) *newly = 0;
    if (!s) return 0;

    for (size_t i = 0; i < n; i++) {
        const hb_track_family_t f = hb_tracker_classify(&s[i].adv);
        if (f == HB_TRACK_FAMILY_NONE) continue;

        /* One row per family, not per address: these families rotate their address every few minutes precisely so a
         * list keyed on the address forgets them. The row counts the addresses it arrived under instead. */
        hb_track_row_t *row = NULL;
        for (size_t k = 0; k < s_nrows; k++)
            if (s_rows[k].family == f) { row = &s_rows[k]; break; }
        if (!row) {
            if (s_nrows >= HB_TRACK_ROWS) continue;   /* the page cannot show more, and a row nobody sees is a lie */
            row = &s_rows[s_nrows++];
            memset(row, 0, sizeof *row);
            row->family = f;
            row->conf = HB_CONF_HIGH;
            row->first_ms = now_ms;
            row->rssi_first = s[i].rssi;
            row->rssi_min = s[i].rssi;
            row->rssi_max = s[i].rssi;
        }
        row->last_ms = now_ms;
        row->rssi_last = s[i].rssi;
        if (s[i].rssi < row->rssi_min) row->rssi_min = s[i].rssi;
        if (s[i].rssi > row->rssi_max) row->rssi_max = s[i].rssi;
        row->detections++;
        if (memcmp(row->last_addr, s[i].addr, 6) != 0) {
            row->addrs++;                              /* a new address carrying the same signature */
            memcpy(row->last_addr, s[i].addr, 6);
        }
        const bool met = condition_met(row);
        if (met && !row->alerting) { row->alerting = true; crossed++; }
    }

    for (size_t k = 0; k < s_nrows; k++)
        if (s_rows[k].alerting) alerting++;
    if (newly) *newly = crossed;
    return alerting;
}

size_t hb_tracker_rows(hb_track_row_t *out, size_t max)
{
    const size_t n = s_nrows < max ? s_nrows : max;
    if (out && n) memcpy(out, s_rows, n * sizeof s_rows[0]);
    return n;
}

const char *hb_tracker_family_name(hb_track_family_t f)
{
    switch (f) {
    case HB_TRACK_APPLE_FINDMY:     return "Find My tag";
    case HB_TRACK_SAMSUNG_SMARTTAG: return "SmartTag";
    case HB_TRACK_GOOGLE_FINDMY:    return "Find My Device";
    case HB_TRACK_TILE:             return "Tile";
    default:                        return "no tracker family";
    }
}

const char *hb_tracker_family_note(hb_track_family_t f)
{
    switch (f) {
    case HB_TRACK_APPLE_FINDMY:     return "an Apple Find My payload";
    case HB_TRACK_SAMSUNG_SMARTTAG: return "Samsung's SmartTag service";
    case HB_TRACK_GOOGLE_FINDMY:    return "Google's Find My Device service";
    case HB_TRACK_TILE:             return "Tile's service";
    default:                        return "no tracker signature";
    }
}
