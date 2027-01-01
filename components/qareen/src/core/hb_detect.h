// The defensive rule engine: pure functions over frames and a clock.
// No LVGL, no radio, no allocation. The radio hands it frames; it hands back
// findings. Everything it decides is testable on a desktop, and the vectors in
// host/tests/test_detect.c are its contract.
//
// A finding is a statement about what one radio heard in one window. It is not
// a statement that an attack happened (file 19, 19.3).

#ifndef HB_DETECT_H
#define HB_DETECT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "hb_rsn.h"

typedef enum {
    HB_FR_BEACON = 0,
    HB_FR_PROBE_REQ,
    HB_FR_DEAUTH,
    HB_FR_DISASSOC,
} hb_frame_type_t;

typedef enum {
    HB_SEC_OPEN = 0, HB_SEC_WEP, HB_SEC_WPA2, HB_SEC_WPA3, HB_SEC_OWE,
    HB_SEC_UNKNOWN,
} hb_sec_t;
typedef enum { HB_AKM_PSK = 0, HB_AKM_ENTERPRISE } hb_akm_t;
typedef enum { HB_PMF_NONE = 0, HB_PMF_CAPABLE, HB_PMF_REQUIRED } hb_pmf_t;

// The security fingerprint used by the twin rules is a class, not a raw tuple
// (file 19, 19.2 R4b). Comparing tuples reports a network mid-upgrade, which is
// everywhere, as an attack.
typedef enum {
    HB_CLASS_OPEN = 0,
    HB_CLASS_WEP,
    HB_CLASS_WPA2_PSK,
    HB_CLASS_WPA2_ENT,
    HB_CLASS_WPA3_PSK,
    HB_CLASS_WPA3_PSK_TRANS,
    HB_CLASS_WPA3_ENT,
    HB_CLASS_OWE,
    HB_CLASS_UNKNOWN,
} hb_sec_class_t;

typedef struct {
    uint32_t ts_ms;
    uint8_t type;                 // hb_frame_type_t
    uint8_t reason;               // deauth/disassoc reason code
    uint8_t bssid[6];
    uint8_t src[6];
    /* C38: address 1, the receiver. On a deauth it is what tells a broadcast flood (all ones) from one aimed at a
     * single client, which is the first thing a person asks about a disconnection. */
    uint8_t dst[6];
    /* C38: the Protected Frame bit of the frame control field. A deauth on a network with 802.11w is protected, and a
     * protected burst is an attempt the clients ignore rather than one that worked - the page must not say the second
     * thing about the first. */
    bool protected_frame;
    uint8_t ssid_len;
    char ssid[33];
    uint8_t sec;                  // hb_sec_t
    uint8_t akm;                  // hb_akm_t
    uint8_t transition;           // WPA3 transition mode advertised
    uint8_t pmf;                  // hb_pmf_t
    int8_t rssi;
    uint16_t chan;
    /* A4: the WPS vendor element was in this beacon (221, OUI 00-50-F2, type 0x04). Its presence is a flag; its absence
     * is not "off", because a beacon may simply not advertise it. */
    bool wps;
} hb_frame_t;

typedef enum {
    HB_RULE_DEAUTH = 0,           // R1
    HB_RULE_BEACON,               // R2
    HB_RULE_PROBE,                // R3
    HB_RULE_TWIN_BSSID,           // R4a
    HB_RULE_TWIN_SEC,             // R4b
    HB_RULE_TWIN_BASELINE,        // R4c
    /* R4d: one BSSID beaconing for many names - KARMA/MANA. A twin is one name on two addresses; this is the
     * opposite shape and a different attack, so it is a different rule and not a flag on R4a. */
    HB_RULE_TWIN_MANY_SSID,
    /* A3 FAKE AP STORM: many new addresses in one window, split by the locally-administered bit. Two rules because
     * the two shapes must not read the same to a person: a storm of randomised addresses is an attack tool, and a
     * dense neighbourhood over the same count is a dense neighbourhood. */
    HB_RULE_STORM,
    HB_RULE_STORM_DENSE,
    HB_RULE_OPEN_DOWNGRADE,       // R5
    HB_RULE_TRACKER,              // A6: a BLE advertisement in a tracker family, seen following
    HB_RULE_SURVEILLANCE,         // A7: a camera, ALPR or body-camera signature in the room
    HB_RULE_COUNT
} hb_rule_t;

typedef enum { HB_CONF_NONE = 0, HB_CONF_LOW, HB_CONF_MEDIUM, HB_CONF_HIGH } hb_conf_t;
typedef enum { HB_SEV_NONE = 0, HB_SEV_WATCH, HB_SEV_ALERT } hb_sev_t;

typedef struct {
    hb_rule_t rule;
    hb_sev_t sev;
    hb_conf_t conf;
    uint32_t count;               // observed frames in the window
    uint32_t window_ms;           // the window that produced it
    uint8_t radio;                // which radio heard it: one radio on this board
    uint16_t chan;                // the channel this frame was heard on
    uint16_t other_chan;          // the channel the other BSSID was heard on
    uint32_t gap_ms;              // time between the two sightings
    uint8_t bssid[6];
    uint8_t src[6];               // the transmitter that sent the frames counted
    uint8_t dst[6];               // address 1 of the newest one: all ones is broadcast
    bool protected_frame;         // 802.11w: an attempt clients ignore, not one that worked
    char ssid[33];
    uint8_t reason_top[3];        // up to three reason codes, most frequent first
    uint16_t reason_n[3];
    bool blind;                   // the frames cannot be seen on this network
} hb_finding_t;

/* A3 FAKE AP STORM's numbers: what the window holds, read by the rule and by the page from one place so the screen
 * and the finding cannot disagree. same_prefix is 0 until the page asks for it; the rule does not need it. */
typedef struct {
    uint32_t new_bssids;     /* distinct addresses first seen inside the window */
    uint32_t new_local;      /* of those, how many carry a locally administered address */
    uint32_t dropped;        /* addresses the table could not hold - counted, never dropped silently */
    uint32_t window_ms;
    uint8_t  local_ratio;    /* new_local as a percentage of new_bssids, 0 when the window is empty */
} hb_storm_t;
void hb_detect_storm(hb_storm_t *out);
/* A4 NEIGHBOURHOOD's inventory: one row per access point, in the order the page draws them - channel first, then the
 * stronger signal. rssi is a decaying average, not the newest sample, because one frame's signal is noise. */
typedef struct {
    char ssid[33];
    uint8_t bssid[6];
    uint16_t chan;
    int16_t rssi;
    uint8_t cls;              /* hb_sec_class_t */
    uint8_t pmf;              /* hb_pmf_t */
    bool wps;                 /* the WPS element was advertised */
    bool named;               /* the SSID is not hidden */
    uint32_t frames;          /* beacons heard for this address in this session */
} hb_ap_t;
/* Fills up to max rows, ordered by channel then by signal, and returns how many. */
size_t hb_detect_aps(hb_ap_t *out, size_t max);
/* How many addresses the table could not hold: a count that stopped counting says so. */
uint32_t hb_detect_aps_dropped(void);
/* Frames per second on one channel, over the time it actually measured (0 when nothing has been heard on it). */
void hb_detect_chan_load(uint16_t chan, uint32_t *fps, uint32_t *elapsed_ms);
void hb_detect_reset(void);

/* Retained findings: the mirror keeps what it decided. A finding used to live
 * only in the caller's stack buffer, so every rule except the twin counters
 * the app happened to keep was discarded as soon as the callback returned
 * (QAR-H07). The engine now retains the newest findings in a fixed ring,
 * counts every finding by rule, and counts how many the ring overwrote, so
 * "nothing happened" and "the record rolled over" are different facts. */
#define HB_FINDINGS_RETAINED 16

/* One bounded text form for retained findings, shared by the console and any
 * later gated evidence export. Returns the bytes the full record needs,
 * excluding the NUL; when cap is smaller the output is truncated and still
 * NUL-terminated, so a caller can tell a short buffer from a short record. */

// A baseline entry is a network the owner has recorded: the SSID, the security
// it had, and one BSSID. Storing it is a privacy decision (file 19, 19.6).
bool hb_detect_baseline_add(const char *ssid, uint8_t sec, const uint8_t bssid[6]);
size_t hb_detect_baseline_count(void);

/* Q357: an entry as a caller can read it, so "which networks is this device choosing not to alert on" has an
 * answer that is not a debugger. The count was the only reader before this. */
typedef struct {
    char ssid[33];
    uint8_t sec;
    uint8_t bssid[6];
} hb_baseline_entry_t;

/* Remove an entry by SSID. False when there is no such entry, which is the negative the caller has to be able
 * to tell apart from a removal: "I forgot it" and "there was nothing to forget" are different facts. */
bool hb_detect_baseline_forget(const char *ssid);

/* Copy up to max entries into out and return how many were written. A short buffer lists what fits; it is not
 * an error and it does not overrun. */
size_t hb_detect_baseline_list(hb_baseline_entry_t *out, size_t max);

// Feed one frame. Returns the number of findings written to out[0..max), which
// is zero most of the time: findings fire on a transition, not on every frame.
size_t hb_detect_feed(const hb_frame_t *f, hb_finding_t *out, size_t max);

/* The deauth severity for one BSSID, decayed to now_ms: the same number the R1 rule compares against, so anything
 * that draws it cannot disagree with the rule that fired. HB_SEV_NONE for a BSSID no deauth has been seen from.
 *
 * Corrected 2026-12-21: this said "a page that draws it", and no page does. The only caller in the tree is
 * host/tests/test_detect.c, seven times, so the function is kept alive by its own suite - the callers gate lists it
 * among the seven with no caller outside their file. It is kept because it is the rule's own reference value and the
 * decay is tested through it, but the sentence above should not imply a consumer that does not exist. Either a page
 * draws it, or it goes with its tests; that is a decision for whoever next touches the page, not this comment's. */
hb_sev_t hb_detect_deauth_sev(const uint8_t bssid[6], uint32_t now_ms);
hb_sec_class_t hb_sec_class_of_rsn(const hb_rsn_info_t *rsn, bool privacy);

// Parse one frame exactly as the radio hands it over and feed the rules. This is
// the shipped path: the promiscuous callback calls it, so the rules the host
// suite tests are the rules that run on the device. Before it existed the engine
// was reached only from its own test file and the Defense app counted frames with
// a private copy of the same rules (Q14).
// Returns the number of findings written. Management frames only: the rules read
// beacons, probe requests, deauths and disassociations.
size_t hb_detect_feed_raw(const uint8_t *f, size_t len, int8_t rssi, uint16_t chan,
                          uint32_t ts_ms, hb_finding_t *out, size_t max);

hb_sec_class_t hb_sec_class_of(const hb_frame_t *f);
/* The shipped classifier: RSN facts plus the beacon privacy bit. A NULL RSN
 * means no RSN element was heard, so privacy distinguishes WEP from open. */
bool hb_class_mismatch(hb_sec_class_t a, hb_sec_class_t b, uint16_t chan_a, uint16_t chan_b);
const char *hb_class_name(hb_sec_class_t c);
const char *hb_band_name(uint16_t chan);

const char *hb_rule_name(hb_rule_t r);
const char *hb_conf_name(hb_conf_t c);
const char *hb_sev_name(hb_sev_t s);
const char *hb_rule_false_positives(hb_rule_t r);

#endif
