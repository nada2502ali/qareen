#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

/* The claim register (defect B6). Every user-visible claim the UI can make is an
 * entry here. A string that is not in this table does not ship: review rejects
 * it.
 *
 * The state a screen draws is DERIVED, never stored. An entry records three
 * facts instead of a verdict:
 *
 *   evidence     NONE | SIMULATED | ON HARDWARE
 *   confirmation NONE | READ BACK
 *   decision     BUILT | GATED | REFUSED
 *
 * and hb_claim_state() turns them into the one word a badge may show. That is
 * the whole point: an earlier version stored the verdict, four rows said PROVEN
 * ("observed on this device, with a record") on a firmware no device has ever
 * run, and nothing in the build could notice. Now PROVEN is not writable at all.
 * It is only reachable through evidence ON_HARDWARE plus confirmation READ_BACK,
 * and the static assertions below refuse to compile a claim that asks for
 * hardware evidence without naming the test and the board that produced it.
 *
 * The badge shows one derived word. The detail screen shows the two axes and the
 * decision, because a person reading "UNPROVEN" needs to know whether that means
 * "the code is here and has never been run" or "we will not build it".
 */

typedef enum {
    HB_CAP_PROVEN = 0,   /* ON HARDWARE + READ BACK: observed, with a record */
    HB_CAP_UNVERIFIED,   /* the call returned, the effect was not read back */
    HB_CAP_UNPROVEN,     /* implemented or gated, never exercised on hardware */
    HB_CAP_REFUSED,      /* will not be built or offered */
} hb_cap_state_t;

typedef enum {
    HB_EVID_NONE = 0,      /* nothing has observed this: no board, no harness */
    HB_EVID_SIMULATED,     /* exercised against the host harness, not a device */
    HB_EVID_ON_HARDWARE,   /* observed on a named board, recorded by a named test */
} hb_evidence_t;

typedef enum {
    HB_RB_NONE = 0,    /* nothing was read back */
    HB_RB_READ_BACK,   /* the effect was read back and matched */
} hb_confirm_t;

typedef enum {
    HB_DEC_BUILT = 0,    /* the code path exists in this tree and does its work */
    HB_DEC_STUB,         /* the code exists and does nothing behind the claim */
    HB_DEC_GATED,        /* exists, and refuses to act without a confirmed scope */
    HB_DEC_REFUSED,      /* not built, and will not be */
} hb_decision_t;

typedef enum {
    HB_SRC_MEASURED = 0, /* read from hardware or the OS this session */
    HB_SRC_DECLARED,     /* from the board profile, not measured */
    HB_SRC_UNAVAILABLE,  /* no source: the screen draws "--" */
} hb_stat_src_t;

typedef struct {
    const char *id;
    const char *text;
    hb_decision_t decision;
    hb_evidence_t evidence;
    hb_confirm_t confirm;
    const char *test_id;   /* NULL unless a named test produced the record */
    const char *hardware;  /* NULL unless observed on a physical board */
} hb_claim_t;

/* The compact form for a badge beside an app name, where the full word would
 * take the whole cell. Same four states, same vocabulary, shorter spelling; the
 * long form stays on the screen that has room for it. */
static inline const char *hb_cap_state_short(hb_cap_state_t s)
{
    switch (s) {
    case HB_CAP_PROVEN:     return "PROVEN";
    case HB_CAP_UNVERIFIED: return "UNVER";
    case HB_CAP_UNPROVEN:   return "UNPROV";
    case HB_CAP_REFUSED:    return "REFUSED";
    default:                return "?";
    }
}

static inline const char *hb_cap_state_name(hb_cap_state_t s)
{
    switch (s) {
    case HB_CAP_PROVEN:     return "PROVEN";
    case HB_CAP_UNVERIFIED: return "NOT VERIFIED";
    case HB_CAP_UNPROVEN:   return "UNPROVEN";
    case HB_CAP_REFUSED:    return "REFUSED";
    default:                return "--";
    }
}

static inline const char *hb_evidence_name(hb_evidence_t e)
{
    switch (e) {
    case HB_EVID_SIMULATED:   return "SIMULATED";
    case HB_EVID_ON_HARDWARE: return "ON HARDWARE";
    default:                return "NONE";
    }
}

static inline const char *hb_confirm_name(hb_confirm_t c)
{
    return c == HB_RB_READ_BACK ? "READ BACK" : "NONE";
}

static inline const char *hb_decision_name(hb_decision_t d)
{
    switch (d) {
    case HB_DEC_STUB:    return "STUB";
    case HB_DEC_GATED:   return "GATED";
    case HB_DEC_REFUSED: return "REFUSED";
    default:             return "BUILT";
    }
}

/* The register. One X-macro list so the same rows feed the array and the
 * compile-time checks; a row added here cannot skip the checks.
 *
 * The sixth argument says whether a hardware record exists, as 1 or 0, because a
 * static assertion needs an integer constant and a pointer is not one. The
 * seventh and eighth name the test and the board that produced that record; they
 * are NULL for every row today, since no board has run this firmware.
 *
 * Rows that were here and are not any more: C13 SUB-GHZ TX (nothing implements
 * it and it is not refused as policy either, so it was a claim with no code) and
 * C27 (a second GPIO row; hb_claim_for_app() returned C16 first, so C27 could
 * never be reached). Both are recorded in docs/FEATURE-INVENTORY.md. */
#define HB_CLAIM_LIST(X)                                                                     \
    /* launcher */                                                                          \
    X("C01", "RECORD WRITTEN",      HB_DEC_BUILT, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL)   \
    X("C02", "NO SCOPE SET",        HB_DEC_BUILT, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL)   \
    X("C03", "INSTALLED",           HB_DEC_BUILT, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL)   \
    X("C04", "SHARED RADIO",        HB_DEC_BUILT, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL)   \
    X("C05", "SYSTEM STATUS",       HB_DEC_BUILT, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL)   \
    /* capabilities */                                                                      \
    X("C10", "WI-FI SCAN",          HB_DEC_BUILT, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL)   \
    X("C11", "BLE SCAN",            HB_DEC_BUILT, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL)   \
    X("C12", "SUB-GHZ RX",          HB_DEC_STUB,  HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL)   \
    X("C13", "SUB-GHZ TRANSMIT",    HB_DEC_REFUSED, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL) \
    X("C14", "NFC READ UID",        HB_DEC_BUILT, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL)   \
    X("C15", "IR TRANSMIT",         HB_DEC_STUB,  HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL)   \
    X("C16", "GPIO",                HB_DEC_BUILT, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL)   \
    /* refused: register B1, file 11 and DECISIONS. A refusal is a promise to the
     * user, so it stays in the table even though no code exists. */                         \
    X("C17", "DEAUTH",              HB_DEC_REFUSED, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL) \
    X("C18", "JAMMING",             HB_DEC_REFUSED, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL) \
    X("C19", "CREDENTIAL CAPTURE",  HB_DEC_REFUSED, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL) \
    /* evidence */                                                                          \
    X("C20", "EVIDENCE CHAIN",      HB_DEC_BUILT, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL)   \
    X("C21", "TIMESTAMP ANCHOR",    HB_DEC_REFUSED, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL) \
    /* Spam and flooding (D74). Refused rather than gated: the interference lands
     * on people who did not consent, and a scope naming one BSSID cannot bound
     * airtime that every device in range shares. Reasons in file 12.5, file 11
     * art. 21 and the DECISIONS entry. */                                                 \
    X("C22", "BEACON FLOOD",        HB_DEC_REFUSED, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL) \
    X("C23", "PROBE FLOOD",         HB_DEC_REFUSED, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL) \
    X("C24", "AUTH FLOOD",          HB_DEC_REFUSED, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL) \
    X("C25", "MESSAGE SPAM",        HB_DEC_REFUSED, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL) \
    /* CSI motion: the code is here and it is receive only, but the threshold has
     * never been set in a still room on a board. */                                       \
    X("C26", "CSI MOTION",          HB_DEC_BUILT, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL)   \
    /* Every launcher app carries a row, so no tile and no header chip can show
     * "no claim" for an app that is in the product. */                                     \
    X("C28", "SENSORS",             HB_DEC_BUILT, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL)   \
    X("C29", "DEFENCE MONITOR",     HB_DEC_BUILT, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL)   \
    X("C30", "ASSESSMENT PLANNER",  HB_DEC_GATED, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL)   \
    X("C31", "ASSET RECON",         HB_DEC_GATED, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL)   \
    X("C32", "FILE BROWSER",        HB_DEC_BUILT, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL)   \
    X("C33", "EVENT LOG",           HB_DEC_BUILT, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL)   \
    X("C34", "CONSOLE",             HB_DEC_BUILT, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL)   \
    X("C35", "SETTINGS",            HB_DEC_BUILT, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL)

#define HB_CLAIM_ROW(id, text, dec, ev, conf, has_rec, test, hw) { id, text, dec, ev, conf, test, hw },
static const hb_claim_t hb_claims[] = { HB_CLAIM_LIST(HB_CLAIM_ROW) };
#undef HB_CLAIM_ROW

#define HB_CLAIM_COUNT (sizeof(hb_claims) / sizeof(hb_claims[0]))

/* The build-time guard, one assertion per row. These are the classes that let a
 * claim outrun its evidence before:
 *   - hardware evidence with no test id and no board named (unfalsifiable),
 *   - a read-back confirmation with nothing observed to read back,
 *   - a refused capability carrying evidence (a contradiction: a refusal has no
 *     implementation to observe).
 * A state that exceeds its evidence cannot be written at all, because the state
 * is derived; these catch the axes being filled in dishonestly. */
static inline void hb_claims_build_checks(void)
{
#define HB_CLAIM_CHECK(id, text, dec, ev, conf, has_rec, test, hw)                             \
    _Static_assert(!((ev) == HB_EVID_ON_HARDWARE && !(has_rec)),                                  \
                   id ": ON HARDWARE requires a named test and a named board");                 \
    _Static_assert(!((conf) == HB_RB_READ_BACK && (ev) == HB_EVID_NONE),                        \
                   id ": READ BACK requires something to have been observed");                  \
    _Static_assert(!((dec) == HB_DEC_REFUSED && (ev) != HB_EVID_NONE),                            \
                   id ": a refused capability cannot carry evidence");                             \
    _Static_assert(!((dec) == HB_DEC_STUB && (ev) != HB_EVID_NONE),                                \
                   id ": a stub cannot carry evidence - nothing behind the claim can observe");
    HB_CLAIM_LIST(HB_CLAIM_CHECK)
#undef HB_CLAIM_CHECK
}

/* The one word a badge may draw. This is the only path from the axes to a
 * verdict, and it cannot return PROVEN without hardware evidence that was read
 * back. */
static inline hb_cap_state_t hb_claim_state(const hb_claim_t *c)
{
    if (!c) return HB_CAP_UNPROVEN;
    if (c->decision == HB_DEC_REFUSED) return HB_CAP_REFUSED;
    if (c->evidence == HB_EVID_ON_HARDWARE)
        return c->confirm == HB_RB_READ_BACK ? HB_CAP_PROVEN : HB_CAP_UNVERIFIED;
    if (c->evidence == HB_EVID_SIMULATED)
        return c->confirm == HB_RB_READ_BACK ? HB_CAP_UNVERIFIED : HB_CAP_UNPROVEN;
    return HB_CAP_UNPROVEN;
}

/* The two axes plus the decision, for the detail screen and the console. A
 * record that names a test and a board prints them; nothing else may. */
static inline const char *hb_claim_axes(const hb_claim_t *c, char *buf, size_t n)
{
    if (!buf || !n) return "";
    if (!c) { snprintf(buf, n, "no capability claim"); return buf; }
    if (c->evidence == HB_EVID_ON_HARDWARE && c->test_id && c->hardware)
        snprintf(buf, n, "evidence: %s (%s on %s)  confirmation: %s  decision: %s",
                 hb_evidence_name(c->evidence), c->test_id, c->hardware,
                 hb_confirm_name(c->confirm), hb_decision_name(c->decision));
    else
        snprintf(buf, n, "evidence: %s  confirmation: %s  decision: %s",
                 hb_evidence_name(c->evidence), hb_confirm_name(c->confirm),
                 hb_decision_name(c->decision));
    return buf;
}

static inline const hb_claim_t *hb_claim_by_id(const char *id)
{
    if (!id) return 0;
    /* Full comparison. An earlier version compared two characters, so every
     * C1x id resolved to C10 and every refused C2x resolved to C20: the
     * launcher drew WI-FI SCAN on a deauth tile and PROVEN on BLE. */
    for (uint32_t i = 0; i < HB_CLAIM_COUNT; i++)
        if (!strcmp(hb_claims[i].id, id)) return &hb_claims[i];
    return 0;
}

/* How many claims sit in one state. The launcher prints these counts rather
 * than a hand-written total that drifts away from the table. */
static inline uint16_t hb_claim_count_state(hb_cap_state_t s)
{
    uint16_t n = 0;
    for (uint32_t i = 0; i < HB_CLAIM_COUNT; i++)
        if (hb_claim_state(&hb_claims[i]) == s) n++;
    return n;
}

/* An application does not carry its own claim id: the mapping lives here, next
 * to the register, so adding an app cannot invent a capability state in a
 * screen. An app with no entry makes no capability claim. */
typedef struct { const char *app, *claim; } hb_app_claim_t;
static const hb_app_claim_t hb_app_claims[] = {
    { "wifi",    "C10" },
    { "ble",     "C11" },
    { "subghz",  "C12" },   /* receive path only; transmit is not built and not claimed */
    { "nfc",     "C14" },
    { "ir",      "C15" },
    { "gpio",    "C16" },
    { "monitor", "C05" },
    { "csi",     "C26" },
    { "sensors",  "C28" },
    { "defense",  "C29" },
    { "mission",  "C30" },
    { "recon",    "C31" },
    { "files",    "C32" },
    { "logs",     "C33" },
    { "terminal", "C34" },
    { "settings", "C35" },
};

static inline const char *hb_claim_for_app(const char *app)
{
    if (!app) return 0;
    for (uint32_t i = 0; i < sizeof(hb_app_claims) / sizeof(hb_app_claims[0]); i++)
        if (!strcmp(hb_app_claims[i].app, app)) return hb_app_claims[i].claim;
    return 0;
}

/* A statistic is drawn through this, never straight from the number: a declared
 * value is marked with ~ and a missing source is drawn as --, so a screen cannot
 * present a profile default as a measurement. */
static inline const char *hb_stat_fmt(hb_stat_src_t src, const char *value, char *buf, size_t n)
{
    if (!buf || n == 0) return "";
    if (src == HB_SRC_UNAVAILABLE || !value || !value[0]) snprintf(buf, n, "--");
    else if (src == HB_SRC_DECLARED) snprintf(buf, n, "~%s", value);
    else snprintf(buf, n, "%s", value);
    return buf;
}
