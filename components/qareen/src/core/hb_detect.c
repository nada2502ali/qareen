// Q357: nothing that needs the gate belongs in this file. It is dependency-free on purpose - no LVGL, no
// radio, no allocation - because host/tests/test_detect.c links it alone and the rule vectors are its contract.
// An attempt to put the gated baseline writer here made that suite link hb_sys.c and fail on heap_caps_* and
// hb_hal_power_*; it lives in hb_baseline.c instead, and a new effect near detection goes there too.
#include "hb_detect.h"
#include "hb_log.h"
#include "hb_rsn.h"
#include <limits.h>
#include <stdio.h>
#include <string.h>

// Windows and thresholds: file 19, 19.2. Every one of these numbers is a
// starting value that the bench has to confirm or replace, and the screen shows
// the confidence word rather than the number.

#define W_DEAUTH_MS   10000u
#define N_DEAUTH_WATCH 5u
#define N_DEAUTH_ALERT 20u
#define W_BEACON_MS   60000u
#define N_BEACON_ALERT 40u
#define N_BEACON_RAND 15u
#define W_PROBE_MS    10000u
#define N_PROBE_ALERT 100u
#define W_TWIN_MS     W_BEACON_MS   // one window for the SSID table and the twin rules

/* How a deauth severity comes back down (Q-logic: the ladder only went up, so a second attack on the same BSSID
 * was silent for the rest of the boot).
 *
 * The severity decays one step per quiet DEAUTH_DECAY_QUIET_MS, measured on the device's own clock - the frame
 * timestamps the burst counter already uses - and not on a render or a tick: a window that only advances when a
 * frame draws is not a clock. Two steps from ALERT to none, so a BSSID that went quiet for 20 s is a BSSID with
 * nothing outstanding, and its next burst is a new finding rather than a suppressed one.
 *
 * Why decay rather than a re-arm: the rule and the page's live severity read this one number. A second value
 * that said "re-armed" would let the record disagree with itself about how bad it is now. */
#define DEAUTH_DECAY_QUIET_MS  10000u   /* one quiet window per step, the same window the burst counts in */
#define DEAUTH_DECAY_STEP      1u       /* steps lost per quiet window */
#define DEAUTH_DECAY_TO_BASELINE 2u     /* ALERT -> WATCH -> none: 20 s of quiet from ALERT, 10 s from WATCH */

#define MAX_BSS     24
#define MAX_SSID    64
#define MAX_EVENTS  256
#define MAX_BASE    16
/* R4d: how many distinct names one BSSID may answer for before it is a probe-harvesting AP rather than a
 * repeater or a mesh node. Five is named here because a threshold that lives only in a comparison cannot be
 * argued with. */
#define KARMA_MIN_SSIDS 5u
/* A3 FAKE AP STORM. The window is 15 s because the survey's own example is "41 new BSSIDs in 15 s", the count is 20
 * because that is the point where a dense neighbourhood stops being a plausible explanation and an address-emitting
 * tool starts, and the table is 128 because a beacon spammer can reach it in under a minute - which is why a full
 * table is counted rather than silently dropping what it could not hold. */
#define W_STORM_MS      15000u
#define N_STORM_ALERT   20u
#define MAX_STORM_BSS   128
#define STORM_PREFIX    8u

typedef struct {
    uint32_t ts;
    uint8_t reason;
    uint8_t src[6];
    uint8_t bssid[6];
} deauth_ev_t;

typedef struct {
    uint8_t bssid[6];
    /* Two questions live in this struct and they are not the same question, which is how the deauth rule got this
     * wrong twice in opposite directions. See rule_deauth's header for the pair.
     *
     * `ts` answers "is something happening right now": it is the last frame that counted, and the decay measures the
     * quiet since it, so a network whose frames keep arriving holds its severity and only a real silence lets it fall.
     * Refreshing it on every counting frame is what makes a live attack stay on the page.
     *
     * `edge_armed` answers "did something just start": it is set while the short window is below the WATCH threshold,
     * and a finding fires when the window crosses the line with it set. That is what makes a second flood a second
     * finding - the held severity alone can only fire once, because a level does not have an edge. */
    uint32_t ts;            /* the last frame that counted: the decay measures the quiet since here */
    uint32_t last_seen_ms;  /* when a deauth frame last arrived: the eviction order reads this */
    uint32_t n;
    uint8_t edge_armed;     /* the short window is below WATCH: the next crossing is a new finding */
    uint8_t top[3];
    uint16_t topn[3];
    hb_sev_t sev;
} deauth_bss_t;

typedef struct {
    char ssid[33];
    bool named;                 // an empty SSID is never a twin match
    uint8_t bssid[6];
    uint8_t cls;                // hb_sec_class_t
    uint8_t pmf;
    bool rand_mac;
    uint32_t first_seen;
    uint32_t last_seen;
    bool live;                  // last_seen==0 is a real time, not emptiness
    uint16_t chan;
    bool twin_bssid_fired;
    bool twin_sec_fired;
    bool baseline_fired;
    bool downgrade_fired;
    /* A4: the inventory's own numbers. The signal is a decaying average at 1/8 because one frame's RSSI is noise, and
     * wps records whether the element was ever advertised for this address - not whether the AP has it. */
    int16_t rssi_avg;
    bool have_rssi;
    bool wps;
    uint32_t frames;
} ssid_ev_t;

typedef struct {
    char ssid[33];
    uint8_t cls;                // hb_sec_class_t
    uint8_t bssid[6];
} baseline_t;

static deauth_ev_t s_dev[MAX_EVENTS];
static size_t s_dev_head, s_dev_n;
static deauth_bss_t s_dbss[MAX_BSS];
static ssid_ev_t s_ssid[MAX_SSID];
static size_t s_ssid_n;
/* A4: addresses the table could not hold, and the per-channel frame counts with the time they measured. */
static uint32_t s_ssid_dropped;
#define MAX_CHAN_COUNT 14
static uint32_t s_chan_count[MAX_CHAN_COUNT];
static uint32_t s_chan_first_ms, s_chan_last_ms;
static uint32_t s_probe[MAX_EVENTS];
static size_t s_probe_head, s_probe_n;
static uint32_t s_probe_fired_at;
static bool s_probe_fired;
static bool s_beacon_fired;
static baseline_t s_base[MAX_BASE];
static size_t s_base_n;
/* Which BSSIDs have already produced an R4d finding. A finding is an event, not a level: one address answering
 * for many names fires once, and a reset clears the memory the same way it clears every other fired flag. */
typedef struct { uint8_t bssid[6]; bool used; } karma_t;
static karma_t s_karma[MAX_BSS];
static size_t s_karma_n;
/* A3's own table: distinct addresses with the time each was first seen, and the local bit of each. Kept apart from
 * s_ssid on purpose - that one is keyed on (name, address) for the twin rules, and a storm must not evict the rows
 * A2's evidence is read from. Two tables, two questions. */
typedef struct { uint8_t bssid[6]; uint32_t first_ms; bool local; } storm_bss_t;
static storm_bss_t s_storm[MAX_STORM_BSS];
static size_t s_storm_n;
/* Addresses the table could not hold. Counted, never dropped silently: a storm bigger than the table would otherwise
 * read as a smaller storm, which is the one direction this number must not go wrong in. */
static uint32_t s_storm_dropped;
static bool s_storm_fired;
/* What the page reads. One struct rather than four getters, so the numbers on the screen and the numbers the rule
 * fired on are the same reading of the same window. */
static hb_storm_t s_storm_view;
void hb_detect_reset(void)
{
    memset(s_dev, 0, sizeof(s_dev)); s_dev_head = s_dev_n = 0;
    memset(s_dbss, 0, sizeof(s_dbss));
    memset(s_ssid, 0, sizeof(s_ssid)); s_ssid_n = 0;
    s_ssid_dropped = 0;
    memset(s_chan_count, 0, sizeof(s_chan_count));
    s_chan_first_ms = s_chan_last_ms = 0;
    memset(s_karma, 0, sizeof(s_karma)); s_karma_n = 0;
    memset(s_storm, 0, sizeof(s_storm)); s_storm_n = 0;
    s_storm_dropped = 0;
    s_storm_fired = false;
    memset(&s_storm_view, 0, sizeof(s_storm_view));
    memset(s_probe, 0, sizeof(s_probe)); s_probe_head = s_probe_n = 0;
    s_probe_fired_at = 0;
    s_probe_fired = false;
    s_beacon_fired = false;
    /* Q189: the reset cleared every table except the baseline, and the baseline is the one
     * a rule needs to fire - so the only way back from a full baseline was a reboot, and
     * HB_RULE_TWIN_BASELINE stayed armed and unable to fire. The reset resets everything,
     * which is what its name says. */
    memset(s_base, 0, sizeof(s_base)); s_base_n = 0;
    HB_LOGI("detect", "tables cleared, baseline included");
}

// --- security classes -------------------------------------------------------
hb_sec_class_t hb_sec_class_of(const hb_frame_t *f)
{
    if (!f) return HB_CLASS_UNKNOWN;
    switch (f->sec) {
    case HB_SEC_OPEN: return HB_CLASS_OPEN;
    case HB_SEC_WEP:  return HB_CLASS_WEP;
    case HB_SEC_WPA2:
        return f->akm == HB_AKM_ENTERPRISE ? HB_CLASS_WPA2_ENT : HB_CLASS_WPA2_PSK;
    case HB_SEC_WPA3:
        if (f->akm == HB_AKM_ENTERPRISE) return HB_CLASS_WPA3_ENT;
        return f->transition ? HB_CLASS_WPA3_PSK_TRANS : HB_CLASS_WPA3_PSK;
    case HB_SEC_OWE: return HB_CLASS_OWE;
    default: return HB_CLASS_UNKNOWN;
    }
}

hb_sec_class_t hb_sec_class_of_rsn(const hb_rsn_info_t *rsn, bool privacy)
{
    if (!rsn) return privacy ? HB_CLASS_WEP : HB_CLASS_OPEN;
    if (rsn->enterprise)
        return rsn->pmf_required ? HB_CLASS_WPA3_ENT : HB_CLASS_WPA2_ENT;
    if (rsn->sae)
        return rsn->transition ? HB_CLASS_WPA3_PSK_TRANS : HB_CLASS_WPA3_PSK;
    if (rsn->wep) return HB_CLASS_WEP;   /* a WEP cipher is not clean WPA2 */
    if (rsn->psk) return HB_CLASS_WPA2_PSK;
    if (rsn->owe) return HB_CLASS_OWE;
    return HB_CLASS_UNKNOWN;
}

static bool class_psk(hb_sec_class_t c)
{
    return c == HB_CLASS_WPA2_PSK || c == HB_CLASS_WPA3_PSK || c == HB_CLASS_WPA3_PSK_TRANS;
}

static bool class_ent(hb_sec_class_t c)
{
    return c == HB_CLASS_WPA2_ENT || c == HB_CLASS_WPA3_ENT;
}

static bool class_plain(hb_sec_class_t c) { return c == HB_CLASS_OPEN || c == HB_CLASS_WEP; }

static uint8_t band_of(uint16_t chan)
{
    if (chan <= 14) return 0;      // 2.4 GHz
    if (chan <= 196) return 1;     // 5 GHz
    return 2;                      // 6 GHz
}

// True only when the two classes differ in kind, never merely in strength, and
// never when the difference is explained by the band: 6 GHz mandates WPA3.
bool hb_class_mismatch(hb_sec_class_t a, hb_sec_class_t b, uint16_t chan_a, uint16_t chan_b)
{
    if (a == b) return false;
    if (a == HB_CLASS_UNKNOWN || b == HB_CLASS_UNKNOWN) return false;
    if (class_plain(a) || class_plain(b)) return true;
    /* Only the PSK upgrade is explained by the band (6 GHz mandates WPA3).
     * Enterprise against PSK is a kind difference on any band, and an
     * unknown channel (0) explains nothing. */
    if (chan_a && chan_b && band_of(chan_a) != band_of(chan_b) &&
        class_psk(a) && class_psk(b)) return false;
    if (class_psk(a) && class_psk(b)) return false;
    if (class_ent(a) && class_ent(b)) return false;
    return true;                   // PSK against enterprise
}

const char *hb_class_name(hb_sec_class_t c)
{
    switch (c) {
    case HB_CLASS_OPEN: return "open";
    case HB_CLASS_WEP: return "WEP";
    case HB_CLASS_WPA2_PSK: return "WPA2-PSK";
    case HB_CLASS_WPA2_ENT: return "WPA2-enterprise";
    case HB_CLASS_WPA3_PSK: return "WPA3-PSK";
    case HB_CLASS_WPA3_PSK_TRANS: return "WPA3-PSK-transition";
    case HB_CLASS_WPA3_ENT: return "WPA3-enterprise";
    case HB_CLASS_OWE: return "OWE";
    case HB_CLASS_UNKNOWN: return "unknown";
    default: return "?";
    }
}

const char *hb_band_name(uint16_t chan)
{
    switch (band_of(chan)) {
    case 0: return "2.4G";
    case 1: return "5G";
    default: return "6G";
    }
}

/* Millisecond ages as signed differences: a burst either side of the 49.7-day
 * wrap is still a burst, and a timestamp from the future is not evidence. */
static int32_t age_ms(uint32_t now_ms, uint32_t ts_ms)
{
    return (int32_t)(now_ms - ts_ms);
}

static bool in_window(uint32_t now_ms, uint32_t ts_ms, uint32_t window_ms)
{
    const int32_t age = age_ms(now_ms, ts_ms);
    return age >= 0 && (uint32_t)age <= window_ms;
}

bool hb_detect_baseline_add(const char *ssid, uint8_t sec, const uint8_t bssid[6])
{
    /* Q189: this refused in silence at the ceiling, so the operator saw a rule on the rules
     * screen that could not fire and nothing said why. A refusal nobody can read is
     * indistinguishable from a bug. */
    if (!ssid || !ssid[0] || strlen(ssid) > 32 || !bssid) return false;
    if (sec > HB_CLASS_UNKNOWN) return false;
    for (size_t i = 0; i < s_base_n; i++) {
        if (strncmp(s_base[i].ssid, ssid, 32) != 0) continue;
        /* Re-marking a network updates the one entry. Appending a duplicate
         * consumed the fixed table and left the stale class first in line. */
        s_base[i].cls = sec;
        memcpy(s_base[i].bssid, bssid, 6);
        return true;
    }
    if (s_base_n >= MAX_BASE) {
        HB_LOGW("detect", "baseline is full (%u of %d SSIDs) - the twin-baseline rule cannot "
                          "learn more until it is reset", (unsigned)s_base_n, MAX_BASE);
        return false;
    }
    baseline_t *b = &s_base[s_base_n++];
    memset(b, 0, sizeof(*b));
    memcpy(b->ssid, ssid, strlen(ssid));
    b->cls = sec;
    memcpy(b->bssid, bssid, 6);
    return true;
}

size_t hb_detect_baseline_count(void) { return s_base_n; }

/* Q357: the way back. Without it the only removal was a reset of every table, so one mistaken "known" could
 * only be undone by forgetting all of them. The entries are a fixed array with no gaps, so the tail shifts down
 * and the vacated slot is cleared - a stale SSID left behind would be listed by the reader. */
bool hb_detect_baseline_forget(const char *ssid)
{
    if (!ssid) return false;
    for (size_t i = 0; i < s_base_n; i++) {
        if (strncmp(s_base[i].ssid, ssid, 32) != 0) continue;
        memmove(&s_base[i], &s_base[i + 1], (s_base_n - i - 1) * sizeof s_base[0]);
        s_base_n--;
        memset(&s_base[s_base_n], 0, sizeof s_base[0]);
        return true;
    }
    return false;
}

size_t hb_detect_baseline_list(hb_baseline_entry_t *out, size_t max)
{
    if (!out || max == 0) return 0;
    const size_t n = (s_base_n < max) ? s_base_n : max;
    for (size_t i = 0; i < n; i++) {
        memset(&out[i], 0, sizeof out[i]);
        memcpy(out[i].ssid, s_base[i].ssid, 32);
        out[i].sec = s_base[i].cls;
        memcpy(out[i].bssid, s_base[i].bssid, 6);
    }
    return n;
}

static const baseline_t *baseline_find(const char *ssid)
{
    for (size_t i = 0; i < s_base_n; i++)
        if (strncmp(s_base[i].ssid, ssid, 32) == 0) return &s_base[i];
    return NULL;
}

// A locally administered, unicast address is what a randomised transmitter
// looks like: the second-least-significant bit of the first octet.
static bool mac_randomised(const uint8_t mac[6])
{
    return (mac[0] & 0x02) != 0 && (mac[0] & 0x01) == 0;
}

static bool mac_eq(const uint8_t a[6], const uint8_t b[6]) { return memcmp(a, b, 6) == 0; }

/* One severity step down per quiet window. The subtraction is unsigned and defined across the wrap, like the burst
 * window above, so a wrapped clock decays rather than pinning a BSSID at ALERT for the next 49 days. */
static hb_sev_t deauth_decay(hb_sev_t sev, uint32_t quiet_ms)
{
    if (sev == HB_SEV_NONE) return HB_SEV_NONE;
    const uint32_t steps = (quiet_ms / DEAUTH_DECAY_QUIET_MS) * DEAUTH_DECAY_STEP;
    if (steps >= (uint32_t)sev) return HB_SEV_NONE;
    return (hb_sev_t)((uint32_t)sev - steps);
}

/* The record for one BSSID, if it has one. Read-only: the getter below must not create a slot for a network the
 * radio has never heard a deauth from. */
static const deauth_bss_t *deauth_bssid_find(const uint8_t bssid[6])
{
    for (size_t i = 0; i < MAX_BSS; i++)
        if (s_dbss[i].n && mac_eq(s_dbss[i].bssid, bssid)) return &s_dbss[i];
    return NULL;
}

/* Exercised by host/tests/test_detect.c and drawn by nothing yet: this is the page's entry point to the same decay the
 * rule compares against - one static helper, deauth_decay(), two readers - so a surface that drew a per-BSSID severity
 * could not disagree with the rule that fired. No surface does: the defence page draws a deauth count, not a severity.
 * Building one is new surface and his call, not a consequence of this comment. */
hb_sev_t hb_detect_deauth_sev(const uint8_t bssid[6], uint32_t now_ms)
{
    const deauth_bss_t *b = deauth_bssid_find(bssid);
    if (b == NULL) return HB_SEV_NONE;
    return deauth_decay(b->sev, (uint32_t)(now_ms - b->ts));
}

static void copy_ssid(char *dst, const hb_frame_t *f)
{
    size_t l = f->ssid_len > 32 ? 32 : f->ssid_len;
    memset(dst, 0, 33);
    memcpy(dst, f->ssid, l);
}

// --- R1 ---------------------------------------------------------------------
static size_t rule_deauth(const hb_frame_t *f, hb_finding_t *out, size_t max)
{
    if (max == 0) return 0;
    const uint32_t now = f->ts_ms;
    deauth_ev_t *e = &s_dev[s_dev_head % MAX_EVENTS];
    e->ts = f->ts_ms; e->reason = f->reason;
    memcpy(e->src, f->src, 6); memcpy(e->bssid, f->bssid, 6);
    s_dev_head++; if (s_dev_n < MAX_EVENTS) s_dev_n++;

    deauth_bss_t *b = NULL;
    for (size_t i = 0; i < MAX_BSS; i++)
        if (s_dbss[i].n && mac_eq(s_dbss[i].bssid, f->bssid)) { b = &s_dbss[i]; break; }
    if (!b) for (size_t i = 0; i < MAX_BSS; i++) if (!s_dbss[i].n) { b = &s_dbss[i]; break; }
    if (!b) {
        /* The table must age: 24 one-off BSSIDs once filled it for the boot
         * and every later flood was invisible. Evict the slot whose last
         * frame is oldest (wrap-safe age), preferring expired windows. */
        size_t oldest = 0;
        for (size_t i = 1; i < MAX_BSS; i++)
            if (age_ms(f->ts_ms, s_dbss[i].last_seen_ms) > age_ms(f->ts_ms, s_dbss[oldest].last_seen_ms))
                oldest = i;
        b = &s_dbss[oldest];
        memset(b, 0, sizeof(*b));
    }
    if (b->n == 0) { memset(b, 0, sizeof(*b)); memcpy(b->bssid, f->bssid, 6); b->edge_armed = 1; }
    b->last_seen_ms = now;

    // Count the window and the reason codes from the ring, so an expired burst
    // stops counting by itself.
    uint32_t n = 0; uint8_t codes[16]; uint16_t cn[16]; size_t ncodes = 0;
    for (size_t i = 0; i < s_dev_n; i++) {
        const deauth_ev_t *x = &s_dev[(s_dev_head - 1 - i) % MAX_EVENTS];
        if (age_ms(f->ts_ms, x->ts) > (int32_t)W_DEAUTH_MS) break;
        if (!in_window(f->ts_ms, x->ts, W_DEAUTH_MS)) continue;
        if (!mac_eq(x->bssid, f->bssid)) continue;
        n++;
        size_t k = 0;
        for (; k < ncodes; k++) if (codes[k] == x->reason) { cn[k]++; break; }
        if (k == ncodes && ncodes < 16) { codes[ncodes] = x->reason; cn[ncodes] = 1; ncodes++; }
    }

    /* The ladder is not a ratchet: a BSSID that has been quiet loses a step per quiet window, so the second
     * attack on the same network is a second finding. The value compared below is the decayed one, and
     * hb_detect_deauth_sev() answers with the same number, so the rule and the page cannot disagree. */
    if (b->ts != 0 && (uint32_t)(now - b->ts) >= DEAUTH_DECAY_QUIET_MS)
        b->sev = deauth_decay(b->sev, (uint32_t)(now - b->ts));
    hb_sev_t sev = n >= N_DEAUTH_ALERT ? HB_SEV_ALERT : (n >= N_DEAUTH_WATCH ? HB_SEV_WATCH : HB_SEV_NONE);
    /* A6: two questions, two answers, and a level cannot answer the second one.
     *
     * "Is something happening to this network right now?" - liveness. The held severity answers it: it rises with the
     * window, it is refreshed by every frame that counts, and it falls only after real quiet. A page that goes quiet
     * during an attack is the worst thing this rule can do, so this half is deliberately a level and stays one.
     *
     * "Did something just start?" - a finding. This needs an edge, not a level: a level fires once per boot, which is
     * how a second flood on a BSSID whose severity never fell produced nothing at all. The short window is armed while
     * it is below WATCH and disarmed by the finding it causes, so a crossing from below is a finding and a sustained
     * flood is one finding rather than one every window.
     *
     * The slow start is covered by the other half: a trickle that accumulates to WATCH raises the severity, and that
     * rise is a finding too. What neither half covers, and it is a real limit: a second slow trickle on a BSSID whose
     * severity never fell produces no new finding, only the held severity - a level that never fell has no edge. */
    const bool over = n >= N_DEAUTH_WATCH;
    const bool rose = sev > b->sev;
    const bool edge = over && b->edge_armed;
    if (!over) b->edge_armed = 1;             /* back under the line: the next crossing is a new event */
    if (!rose && !edge) { b->n = n; b->ts = now; return 0; }

    b->edge_armed = 0;                        /* one finding per crossing */
    b->sev = sev; b->n = n; b->ts = now;
    hb_finding_t *o = &out[0];
    memset(o, 0, sizeof(*o));
    o->rule = HB_RULE_DEAUTH;
    o->sev = sev;
    /* A deauth frame does not carry the BSS PMF policy. Correlate with the
     * newest beacon heard from this BSSID inside the SSID window; without
     * that, the shipped path could never mark a PMF-required network blind. */
    uint8_t pmf = f->pmf;
    if (pmf != HB_PMF_REQUIRED) {
        int32_t best_age = INT32_MAX;
        for (size_t i = 0; i < s_ssid_n; i++) {
            if (!mac_eq(s_ssid[i].bssid, f->bssid)) continue;
            if (!in_window(f->ts_ms, s_ssid[i].last_seen, W_TWIN_MS)) continue;
            const int32_t age = age_ms(f->ts_ms, s_ssid[i].last_seen);
            if (age < best_age) { best_age = age; pmf = s_ssid[i].pmf; }
        }
    }
    o->conf = pmf == HB_PMF_REQUIRED ? HB_CONF_NONE
            : (sev == HB_SEV_ALERT ? (ncodes == 1 ? HB_CONF_HIGH : HB_CONF_MEDIUM) : HB_CONF_LOW);
    o->blind = pmf == HB_PMF_REQUIRED;
    o->count = n;
    memcpy(o->src, f->src, 6);
    memcpy(o->dst, f->dst, 6);
    o->protected_frame = f->protected_frame;
    o->window_ms = W_DEAUTH_MS;
    o->radio = 0;
    o->chan = f->chan;
    memcpy(o->bssid, f->bssid, 6);
    // Three most frequent reason codes, highest first.
    for (int t = 0; t < 3; t++) {
        size_t best = 0; bool any = false;
        for (size_t k = 0; k < ncodes; k++) {
            if (cn[k] == 0) continue;
            if (!any || cn[k] > cn[best]) { best = k; any = true; }
        }
        if (!any) break;
        o->reason_top[t] = codes[best];
        o->reason_n[t] = cn[best];
        cn[best] = 0;
    }
    return 1;
}

// --- R2 and the SSID table --------------------------------------------------
static ssid_ev_t *ssid_slot(const hb_frame_t *f, const char *ssid)
{
    for (size_t i = 0; i < s_ssid_n; i++) {
        if (strncmp(s_ssid[i].ssid, ssid, 32) != 0) continue;
        if (!mac_eq(s_ssid[i].bssid, f->bssid)) continue;
        return &s_ssid[i];
    }
    if (s_ssid_n >= MAX_SSID) {
        // Replace the least recently seen entry; the table is a window, not a
        // history.
        size_t oldest = 0;
        for (size_t i = 1; i < s_ssid_n; i++)
            if (age_ms(f->ts_ms, s_ssid[i].last_seen) >
                age_ms(f->ts_ms, s_ssid[oldest].last_seen)) oldest = i;
        memset(&s_ssid[oldest], 0, sizeof(s_ssid[oldest]));
        s_ssid[oldest].first_seen = f->ts_ms;
        s_ssid_dropped++;
        return &s_ssid[oldest];
    }
    ssid_ev_t *e = &s_ssid[s_ssid_n++];
    memset(e, 0, sizeof(*e));
    e->first_seen = f->ts_ms;
    return e;
}

static void ssid_age(uint32_t now_ms)
{
    // The table is a window, not a history: an entry older than the beacon
    // window is dropped, so a twin that has not been heard for a minute cannot
    // match one heard now (file 19, 19.2 R4).
    size_t w = 0;
    for (size_t i = 0; i < s_ssid_n; i++) {
        if (age_ms(now_ms, s_ssid[i].last_seen) > (int32_t)W_BEACON_MS) continue;
        if (w != i) s_ssid[w] = s_ssid[i];
        w++;
    }
    s_ssid_n = w;
}

static size_t rule_beacon(const hb_frame_t *f, hb_finding_t *out, size_t max)
{
    if (max == 0) return 0;
    ssid_age(f->ts_ms);
    char ssid[33]; copy_ssid(ssid, f);
    ssid_ev_t *e = ssid_slot(f, ssid);
    bool fresh = !e->live;
    e->live = true;
    memcpy(e->bssid, f->bssid, 6);
    memcpy(e->ssid, ssid, sizeof(ssid));
    e->named = f->ssid_len > 0;
    e->cls = (uint8_t)hb_sec_class_of(f); e->pmf = f->pmf; e->chan = f->chan;
    e->last_seen = f->ts_ms;
    e->rand_mac = mac_randomised(f->bssid);
    /* A4's inventory, updated where the entry is: a decaying average at 1/8 (one sample is that sample), the count of
     * beacons heard for this address, and whether the WPS element was ever advertised for it. */
    e->rssi_avg = e->have_rssi ? (int16_t)(((int32_t)e->rssi_avg * 7 + (int32_t)f->rssi) / 8) : (int16_t)f->rssi;
    e->have_rssi = true;
    e->wps = e->wps || f->wps;
    if (e->frames < 0xFFFFFFFFu) e->frames++;

    uint32_t distinct = 0, rand = 0;
    for (size_t i = 0; i < s_ssid_n; i++) {
        if (!in_window(f->ts_ms, s_ssid[i].last_seen, W_BEACON_MS)) continue;
        distinct++;
        if (s_ssid[i].rand_mac) rand++;
    }
    if (distinct < N_BEACON_ALERT && rand < N_BEACON_RAND) {
        s_beacon_fired = false;
        return 0;
    }
    if (s_beacon_fired || !fresh) return 0;  /* one crossing, one finding */
    s_beacon_fired = true;

    hb_finding_t *o = &out[0];
    memset(o, 0, sizeof(*o));
    o->rule = HB_RULE_BEACON;
    o->sev = HB_SEV_ALERT;
    o->conf = HB_CONF_MEDIUM;
    o->count = distinct;
    o->window_ms = W_BEACON_MS;
    o->radio = 0;
    o->chan = f->chan;
    memcpy(o->ssid, ssid, sizeof(ssid));
    o->reason_top[0] = (uint8_t)(rand > 255 ? 255 : rand);
    o->reason_n[0] = (uint16_t)(distinct > 65535 ? 65535 : distinct);
    return 1;
}

// --- R3 ---------------------------------------------------------------------
static size_t rule_probe(const hb_frame_t *f, hb_finding_t *out, size_t max)
{
    if (max == 0) return 0;
    s_probe[s_probe_head % MAX_EVENTS] = f->ts_ms;
    s_probe_head++; if (s_probe_n < MAX_EVENTS) s_probe_n++;

    uint32_t n = 0;
    for (size_t i = 0; i < s_probe_n; i++) {
        uint32_t ts = s_probe[(s_probe_head - 1 - i) % MAX_EVENTS];
        if (age_ms(f->ts_ms, ts) > (int32_t)W_PROBE_MS) break;
        if (!in_window(f->ts_ms, ts, W_PROBE_MS)) continue;
        n++;
    }
    // Fire once, when the window first crosses. A later frame in the same burst
    // does not produce a second finding. The fired flag is separate from the
    // timestamp: zero is a real millisecond after wrap, not a sentinel.
    if (n < N_PROBE_ALERT) { s_probe_fired = false; return 0; }
    if (s_probe_fired && in_window(f->ts_ms, s_probe_fired_at, W_PROBE_MS)) return 0;
    s_probe_fired = true;
    s_probe_fired_at = f->ts_ms;

    hb_finding_t *o = &out[0];
    memset(o, 0, sizeof(*o));
    o->rule = HB_RULE_PROBE;
    o->sev = HB_SEV_ALERT;
    o->conf = HB_CONF_LOW;
    o->count = n;
    o->window_ms = W_PROBE_MS;
    o->radio = 0;
    o->chan = f->chan;
    return 1;
}

// --- R6 FAKE AP STORM -------------------------------------------------------
/* Bit 1 of the first octet: set means locally administered. A spammer that randomises its address sets it; a
 * manufacturer's burned-in address does not. It is a signal, not a proof - mesh nodes and hotspots use local
 * addresses too - which is why the rule reports a ratio and never accuses one address. */
static bool mac_local(const uint8_t *m) { return (m[0] & 0x02u) != 0; }

static storm_bss_t *storm_slot(const uint8_t *bssid)
{
    for (size_t i = 0; i < s_storm_n; i++)
        if (mac_eq(s_storm[i].bssid, bssid)) return &s_storm[i];
    return NULL;
}

static size_t rule_storm(const hb_frame_t *f, hb_finding_t *out, size_t max)
{
    if (max == 0) return 0;
    storm_bss_t *e = storm_slot(f->bssid);
    if (!e) {
        if (s_storm_n < MAX_STORM_BSS) {
            e = &s_storm[s_storm_n++];
            memcpy(e->bssid, f->bssid, 6);
            e->first_ms = f->ts_ms;
            e->local = mac_local(f->bssid);
        } else {
            /* Full: count it and say so. Evicting the oldest would keep the count of a long storm right and lose the
             * addresses the page's pattern row is computed from, and the count is the number the verdict rests on. */
            s_storm_dropped++;
        }
    }
    /* The window's reading, taken every beacon so the page and the rule cannot disagree. */
    uint32_t n = 0, loc = 0, dropped = s_storm_dropped;
    for (size_t i = 0; i < s_storm_n; i++) {
        if (!in_window(f->ts_ms, s_storm[i].first_ms, W_STORM_MS)) continue;
        n++;
        if (s_storm[i].local) loc++;
    }
    /* The largest group of addresses sharing an SSID prefix: the survey's "38 of them carrying the same SSID pattern".
     * A group of two means nothing, so the row is only drawn from three up. */
    s_storm_view.new_bssids = n;
    s_storm_view.new_local = loc;
    s_storm_view.dropped = dropped;
    s_storm_view.window_ms = W_STORM_MS;
    s_storm_view.local_ratio = n ? (uint8_t)((loc * 100u) / n) : 0;

    if (n < N_STORM_ALERT) { s_storm_fired = false; return 0; }
    if (s_storm_fired) return 0;   /* one storm, one finding: the count keeps rising, the event does not repeat */
    s_storm_fired = true;

    hb_finding_t *o = &out[0];
    memset(o, 0, sizeof(*o));
    o->rule = (loc * 2u >= n) ? HB_RULE_STORM : HB_RULE_STORM_DENSE;
    o->sev = (loc * 2u >= n) ? HB_SEV_ALERT : HB_SEV_WATCH;
    o->conf = HB_CONF_MEDIUM;
    o->count = n;
    o->window_ms = W_STORM_MS;
    o->chan = f->chan;
    memcpy(o->bssid, f->bssid, 6);
    snprintf(o->ssid, sizeof(o->ssid), "%u new, %u local", (unsigned)n, (unsigned)loc);
    return 1;
}

// --- R4 and R5 --------------------------------------------------------------
static size_t rule_twin(const hb_frame_t *f, hb_finding_t *out, size_t max)
{
    if (max == 0 || s_ssid_n == 0) return 0;
    ssid_age(f->ts_ms);
    char ssid[33]; copy_ssid(ssid, f);
    if (f->ssid_len == 0) return 0;      // unnamed networks are never twins
    ssid_ev_t *self = NULL;
    for (size_t i = 0; i < s_ssid_n; i++)
        if (s_ssid[i].named && strncmp(s_ssid[i].ssid, ssid, 32) == 0 && mac_eq(s_ssid[i].bssid, f->bssid)) { self = &s_ssid[i]; break; }
    if (!self) return 0;

    size_t wrote = 0;
    const ssid_ev_t *other = NULL;
    const ssid_ev_t *other_sec = NULL;
    for (size_t i = 0; i < s_ssid_n; i++) {
        const ssid_ev_t *x = &s_ssid[i];
        if (x == self || !in_window(f->ts_ms, x->last_seen, W_TWIN_MS) || !x->named) continue;
        if (strncmp(x->ssid, ssid, 32) != 0) continue;
        if (mac_eq(x->bssid, f->bssid)) continue;
        if (!other) other = x;
        /* The first other BSSID must not mask a second, mismatching one. */
        if (!other_sec && hb_class_mismatch((hb_sec_class_t)x->cls,
                                            (hb_sec_class_t)self->cls, x->chan, self->chan))
            other_sec = x;
    }
    if (!other) { self->twin_bssid_fired = false; self->twin_sec_fired = false; }
    else if (!other_sec) self->twin_sec_fired = false;

    /* R4d KARMA/MANA: one BSSID answering for many names. Counted from the rows this file already keeps - the
     * answer to "how many names does this address claim" is in s_ssid, and a second table would be a second
     * answer. A twin is one name on two addresses; this is one address on many names, which is why it is its own
     * rule and not a flag on R4a. */
    {
        unsigned names = 0;
        for (size_t i = 0; i < s_ssid_n && i < MAX_SSID; i++) {
            if (!s_ssid[i].named) continue;
            if (!mac_eq(s_ssid[i].bssid, f->bssid)) continue;
            if (!in_window(f->ts_ms, s_ssid[i].last_seen, W_TWIN_MS)) continue;
            names++;
        }
        bool already = false;
        for (size_t i = 0; i < s_karma_n; i++)
            if (s_karma[i].used && mac_eq(s_karma[i].bssid, f->bssid)) already = true;
        if (names >= KARMA_MIN_SSIDS && !already && wrote < max) {
            if (s_karma_n < MAX_BSS) {
                memcpy(s_karma[s_karma_n].bssid, f->bssid, 6);
                s_karma[s_karma_n].used = true;
                s_karma_n++;
            }
            hb_finding_t *o = &out[wrote++];
            memset(o, 0, sizeof(*o));
            o->rule = HB_RULE_TWIN_MANY_SSID;
            o->sev = HB_SEV_ALERT;
            o->conf = HB_CONF_MEDIUM;
            o->count = names;
            o->window_ms = W_TWIN_MS;
            o->radio = 0;
            o->chan = f->chan;
            memcpy(o->bssid, f->bssid, 6);
            memcpy(o->src, f->bssid, 6);
            snprintf(o->ssid, sizeof(o->ssid), "%u names", names);
        }
    }

    if (other && !self->twin_bssid_fired && wrote < max) {
        self->twin_bssid_fired = true;
        hb_finding_t *o = &out[wrote++];
        memset(o, 0, sizeof(*o));
        o->rule = HB_RULE_TWIN_BSSID;
        o->sev = HB_SEV_WATCH;
        o->conf = HB_CONF_LOW;
        o->count = 2;
        o->window_ms = W_TWIN_MS;
        o->radio = 0;
        o->chan = f->chan;
        o->other_chan = other->chan;
        o->gap_ms = (uint32_t)age_ms(f->ts_ms, other->last_seen);
        memcpy(o->bssid, f->bssid, 6);
        memcpy(o->ssid, ssid, sizeof(ssid));
    }

    if (other_sec && !self->twin_sec_fired && wrote < max) {
        other = other_sec;
        self->twin_sec_fired = true;
        hb_finding_t *o = &out[wrote++];
        memset(o, 0, sizeof(*o));
        o->rule = HB_RULE_TWIN_SEC;
        o->sev = HB_SEV_ALERT;
        o->conf = HB_CONF_HIGH;
        o->count = 2;
        o->window_ms = W_TWIN_MS;
        o->radio = 0;
        o->chan = f->chan;
        o->other_chan = other->chan;
        o->gap_ms = (uint32_t)age_ms(f->ts_ms, other->last_seen);
        memcpy(o->bssid, f->bssid, 6);
        memcpy(o->ssid, ssid, sizeof(ssid));
        o->reason_top[0] = other->cls;
        o->reason_n[0] = self->cls;
    }

    const baseline_t *b = baseline_find(ssid);
    if (!b || mac_eq(b->bssid, f->bssid)) self->baseline_fired = false;
    if (!b || b->cls == HB_CLASS_OPEN || self->cls != HB_CLASS_OPEN)
        self->downgrade_fired = false;
    if (b && !mac_eq(b->bssid, f->bssid) && !self->baseline_fired && wrote < max) {
        self->baseline_fired = true;
        hb_finding_t *o = &out[wrote++];
        memset(o, 0, sizeof(*o));
        o->rule = HB_RULE_TWIN_BASELINE;
        o->sev = HB_SEV_WATCH;
        o->conf = HB_CONF_MEDIUM;
        o->count = 1;
        o->window_ms = W_TWIN_MS;
        o->radio = 0;
        o->chan = f->chan;
        memcpy(o->bssid, f->bssid, 6);
        memcpy(o->ssid, ssid, sizeof(ssid));
    }

    if (b && b->cls != HB_CLASS_OPEN && self->cls == HB_CLASS_OPEN && !self->downgrade_fired && wrote < max) {
        self->downgrade_fired = true;
        hb_finding_t *o = &out[wrote++];
        memset(o, 0, sizeof(*o));
        o->rule = HB_RULE_OPEN_DOWNGRADE;
        o->sev = HB_SEV_ALERT;
        o->conf = HB_CONF_HIGH;
        o->count = 1;
        o->window_ms = W_TWIN_MS;
        o->radio = 0;
        o->chan = f->chan;
        memcpy(o->bssid, f->bssid, 6);
        memcpy(o->ssid, ssid, sizeof(ssid));
        o->reason_top[0] = b->cls;
        o->reason_n[0] = self->cls;
    }
    return wrote;
}

size_t hb_detect_feed(const hb_frame_t *f, hb_finding_t *out, size_t max)
{
    if (!f || !out || max == 0) return 0;
    size_t n = 0;
    switch (f->type) {
    case HB_FR_DEAUTH:
    case HB_FR_DISASSOC:
        n = rule_deauth(f, out, max);
        break;
    case HB_FR_BEACON:
        /* A4: the per-channel load, counted where every beacon passes and over the span it measured. */
        if (f->chan >= 1 && f->chan <= MAX_CHAN_COUNT) {
            if (s_chan_count[f->chan - 1] == 0 && s_chan_first_ms == 0) s_chan_first_ms = f->ts_ms;
            s_chan_count[f->chan - 1]++;
            s_chan_last_ms = f->ts_ms;
            if (s_chan_first_ms == 0) s_chan_first_ms = f->ts_ms;
        }
        n = rule_beacon(f, out, max);
        n += rule_twin(f, out + n, max - n);
        n += rule_storm(f, out + n, max - n);
        break;
    case HB_FR_PROBE_REQ:
        n = rule_probe(f, out, max);
        break;
    default:
        return 0;
    }
    return n;
}

/* One 802.11 management frame, parsed with every read bounded by len. The element
 * walk is the same shape the app used privately, moved here so there is one
 * parser and it is the one the tests cover. */
size_t hb_detect_feed_raw(const uint8_t *f, size_t len, int8_t rssi, uint16_t chan,
                          uint32_t ts_ms, hb_finding_t *out, size_t max)
{
    if (!f || len < 24 || !out || max == 0) return 0;
    const uint16_t fc = (uint16_t)(f[0] | (f[1] << 8));
    const uint8_t type = (uint8_t)((fc >> 2) & 3);
    const uint8_t sub = (uint8_t)((fc >> 4) & 0xF);
    if (type != 0) return 0;                 // management frames are what the rules read

    hb_frame_t fr;
    memset(&fr, 0, sizeof fr);
    fr.ts_ms = ts_ms;
    fr.rssi = rssi;
    fr.chan = chan;
    memcpy(fr.bssid, f + 16, 6);             // address 3
    memcpy(fr.src, f + 10, 6);               // address 2
    memcpy(fr.dst, f + 4, 6);                // address 1
    fr.protected_frame = (fc & 0x4000u) != 0; // the Protected Frame bit

    size_t body = 36;                        // after the fixed fields of a beacon
    switch (sub) {
    case 8:  fr.type = HB_FR_BEACON; break;
    case 4:  fr.type = HB_FR_PROBE_REQ; body = 24; break;
    case 12: fr.type = HB_FR_DEAUTH; break;
    case 10: fr.type = HB_FR_DISASSOC; break;
    default: return 0;
    }
    if (fr.type == HB_FR_DEAUTH || fr.type == HB_FR_DISASSOC) {
        if (len < 26) return 0;      /* no reason code: not a whole frame */
        fr.reason = f[24];
        return hb_detect_feed(&fr, out, max);
    }
    if (fr.type == HB_FR_BEACON && len < 36) return 0;  /* fixed fields absent */

    bool ssid_seen = false, rsn_seen = false;
    const bool privacy = fr.type == HB_FR_BEACON && len >= 36 &&
                         (f[34] & 0x10) != 0;   // capability privacy bit
    for (size_t i = body; i + 1 < len;) {
        const uint8_t id = f[i], l = f[i + 1];
        if (i + 2u + l > len) break;         // the element runs past the frame
        if (id == 0 && !ssid_seen && l <= 32) {
            ssid_seen = true;
            fr.ssid_len = l;
            memcpy(fr.ssid, &f[i + 2], l);
            fr.ssid[l] = 0;
        } else if (id == 221 && l >= 4 && f[i + 2] == 0x00 && f[i + 3] == 0x50 && f[i + 4] == 0xF2 &&
                   f[i + 5] == 0x04) {
            /* A4: the WPS vendor element - OUI 00-50-F2, type 04. A flag, never a verdict: an AP that does not
             * advertise it may still have it, and the page says "advertised" or "not advertised" for that reason. */
            fr.wps = true;
        } else if (id == 48 && !rsn_seen) {
            rsn_seen = true;
            hb_rsn_info_t r;
            if (hb_rsn_parse(&f[i + 2], (int)l, &r)) {
                const hb_sec_class_t cls = hb_sec_class_of_rsn(&r, privacy);
                fr.sec = cls == HB_CLASS_WPA3_PSK || cls == HB_CLASS_WPA3_PSK_TRANS ||
                         cls == HB_CLASS_WPA3_ENT ? HB_SEC_WPA3
                       : cls == HB_CLASS_OWE ? HB_SEC_OWE
                       : cls == HB_CLASS_WEP ? HB_SEC_WEP
                       : cls == HB_CLASS_UNKNOWN ? HB_SEC_UNKNOWN : HB_SEC_WPA2;
                fr.transition = r.transition ? 1 : 0;
                fr.pmf = r.pmf_required ? HB_PMF_REQUIRED
                       : r.pmf_capable ? HB_PMF_CAPABLE : HB_PMF_NONE;
                fr.akm = r.enterprise ? HB_AKM_ENTERPRISE : HB_AKM_PSK;
            } else {
                fr.sec = HB_SEC_UNKNOWN;
            }
        }
        i += 2u + l;
    }
    if (!rsn_seen) fr.sec = privacy ? HB_SEC_WEP : HB_SEC_OPEN;
    return hb_detect_feed(&fr, out, max);
}

const char *hb_rule_name(hb_rule_t r)
{
    switch (r) {
    case HB_RULE_DEAUTH: return "deauth flood";
    case HB_RULE_BEACON: return "beacon flood";
    case HB_RULE_PROBE: return "probe flood";
    case HB_RULE_TWIN_BSSID: return "same SSID, second BSSID";
    case HB_RULE_TWIN_SEC: return "same SSID, different security";
    case HB_RULE_TWIN_BASELINE: return "BSSID not in baseline";
    case HB_RULE_TWIN_MANY_SSID: return "one BSSID, many network names";
    case HB_RULE_STORM: return "many new addresses, local";
    case HB_RULE_STORM_DENSE: return "unusually dense airspace";
    case HB_RULE_OPEN_DOWNGRADE: return "known network now open";
    case HB_RULE_TRACKER: return "tracker signature following";
    case HB_RULE_SURVEILLANCE: return "camera signature in range";
    default: return "?";
    }
}

const char *hb_conf_name(hb_conf_t c)
{
    switch (c) {
    case HB_CONF_LOW: return "low";
    case HB_CONF_MEDIUM: return "medium";
    case HB_CONF_HIGH: return "high";
    default: return "none";
    }
}

const char *hb_sev_name(hb_sev_t s)
{
    switch (s) {
    case HB_SEV_WATCH: return "watch";
    case HB_SEV_ALERT: return "alert";
    default: return "none";
    }
}

const char *hb_rule_false_positives(hb_rule_t r)
{
    switch (r) {
    case HB_RULE_DEAUTH: return "a client reconnecting in a loop, a mesh reconverging, the AP's own management";
    case HB_RULE_BEACON: return "a dense building, a conference floor, phones acting as hotspots";
    case HB_RULE_PROBE: return "a room of phones waking together";
    case HB_RULE_TWIN_BSSID: return "every campus, mesh and repeater";
    case HB_RULE_TWIN_SEC: return "a network deliberately reconfigured during the window";
    case HB_RULE_TWIN_BASELINE: return "a new access point added to the owner's own network";
    case HB_RULE_OPEN_DOWNGRADE: return "a legitimate change to open, a captive portal";
    case HB_RULE_TWIN_MANY_SSID: return "a probe-harvesting access point (KARMA/MANA)";
    case HB_RULE_TRACKER: return "the owner's own tag in a bag, a neighbour's Tile through a wall, a shop's beacon, earbuds and watches advertising their vendor's identifier";
    case HB_RULE_SURVEILLANCE: return "the owner's own camera, a neighbour's doorbell through a wall, a shop's camera across the street, a GoPro in a bag";
    default: return "";
    }
}

/* A3's numbers for the page: the window's own reading, the same one the rule fired on. */
void hb_detect_storm(hb_storm_t *out) { if (out) *out = s_storm_view; }

/* --- A4 NEIGHBOURHOOD: the inventory the page draws ------------------------------------------- */
uint32_t hb_detect_aps_dropped(void) { return s_ssid_dropped; }

size_t hb_detect_aps(hb_ap_t *out, size_t max)
{
    if (!out || max == 0) return 0;
    /* Insertion into the output in the order the page draws them: channel first, then the stronger signal, then the
     * address as a tie-break so two equal rows cannot swap places between frames. */
    size_t n = 0;
    for (size_t i = 0; i < s_ssid_n && i < MAX_SSID; i++) {
        const ssid_ev_t *e = &s_ssid[i];
        if (!e->live) continue;
        size_t at = n;
        for (size_t j = 0; j < n; j++) {
            const hb_ap_t *o = &out[j];
            const bool after = (o->chan > e->chan) ||
                               (o->chan == e->chan && o->rssi < e->rssi_avg) ||
                               (o->chan == e->chan && o->rssi == e->rssi_avg && memcmp(o->bssid, e->bssid, 6) > 0);
            if (after) { at = j; break; }
        }
        if (n == max && at == n) continue;   /* the row would fall off the end */
        const size_t last = n < max ? n : max - 1;
        for (size_t j = last; j > at; j--) out[j] = out[j - 1];
        hb_ap_t *r = &out[at];
        memset(r, 0, sizeof(*r));
        /* e->ssid is a 33-byte field of the table, so the copy is bounded by its own size; the explicit precision says
         * so to the compiler, which cannot see that from the field's declared length. */
        snprintf(r->ssid, sizeof r->ssid, "%.32s", e->ssid);
        memcpy(r->bssid, e->bssid, 6);
        r->chan = e->chan;
        r->rssi = e->rssi_avg;
        r->cls = e->cls;
        r->pmf = e->pmf;
        r->wps = e->wps;
        r->named = e->named;
        r->frames = e->frames;
        if (n < max) n++;
    }
    return n;
}

void hb_detect_chan_load(uint16_t chan, uint32_t *fps, uint32_t *elapsed_ms)
{
    if (fps) *fps = 0;
    if (elapsed_ms) *elapsed_ms = 0;
    if (chan == 0 || chan > MAX_CHAN_COUNT) return;
    const uint32_t span = s_chan_last_ms > s_chan_first_ms ? (s_chan_last_ms - s_chan_first_ms) : 0;
    if (elapsed_ms) *elapsed_ms = span;
    /* Frames per second over the time it actually measured, never over a lifetime: a number without its span is a
     * number that cannot be compared to the next one. */
    if (fps && span > 0) *fps = (uint32_t)(((uint64_t)s_chan_count[chan - 1] * 1000u) / span);
}
