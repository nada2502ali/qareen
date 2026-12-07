#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

/* The claim register (defect B6). Every user-visible claim the UI can make is
 * an entry here with an id and a capability state. A string that is not in this
 * table does not ship: review rejects it. The state is what the screen draws,
 * so a screen cannot invent a success it did not observe. */

typedef enum {
    HB_CAP_PROVEN = 0,   /* observed on this device, with a record */
    HB_CAP_UNVERIFIED,   /* the call returned, the effect was not read back */
    HB_CAP_UNPROVEN,     /* implemented, never exercised */
    HB_CAP_REFUSED,      /* will not be built or offered */
} hb_cap_state_t;

typedef enum {
    HB_SRC_MEASURED = 0, /* read from hardware or the OS this session */
    HB_SRC_DECLARED,     /* from the board profile, not measured */
    HB_SRC_UNAVAILABLE,  /* no source: the screen draws "--" */
} hb_stat_src_t;

typedef struct {
    const char *id;
    const char *text;
    hb_cap_state_t state;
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

static const hb_claim_t hb_claims[] = {
    /* launcher */
    { "C01", "RECORD WRITTEN",        HB_CAP_PROVEN },     /* hb_app_launch writes the record */
    { "C02", "NO SCOPE SET",          HB_CAP_PROVEN },     /* nothing enforces a scope yet: says so */
    { "C03", "INSTALLED",             HB_CAP_PROVEN },     /* count of registered apps */
    { "C04", "SHARED RADIO",          HB_CAP_PROVEN },     /* one 2.4 GHz module, time-sliced */
    { "C05", "COVERAGE",              HB_CAP_UNVERIFIED }, /* duty figure, not a guarantee */
    /* capabilities */
    { "C10", "WI-FI SCAN",            HB_CAP_PROVEN },
    { "C11", "BLE SCAN",              HB_CAP_UNPROVEN },
    { "C12", "SUB-GHZ RX",            HB_CAP_UNPROVEN },
    { "C13", "SUB-GHZ TX",            HB_CAP_UNPROVEN },
    { "C14", "NFC READ UID",          HB_CAP_UNPROVEN },
    { "C15", "IR TRANSMIT",           HB_CAP_UNPROVEN },
    { "C16", "GPIO",                  HB_CAP_UNPROVEN },
    { "C17", "DEAUTH",                HB_CAP_REFUSED },    /* register B1: not offered */
    { "C18", "JAMMING",               HB_CAP_REFUSED },
    { "C19", "CREDENTIAL CAPTURE",    HB_CAP_REFUSED },
    /* evidence */
    { "C20", "EVIDENCE CHAIN",        HB_CAP_UNVERIFIED },
    { "C21", "TIMESTAMP ANCHOR",      HB_CAP_REFUSED },    /* no anchor exists: never claim it */
    /* Spam and flooding (D74). Refused rather than gated: the interference lands
     * on people who did not consent, and a scope naming one BSSID cannot bound
     * airtime that every device in range shares. Reasons in file 12.5, file 11
     * art. 21 and the DECISIONS entry. */
    { "C22", "BEACON FLOOD",          HB_CAP_REFUSED },
    { "C23", "PROBE FLOOD",           HB_CAP_REFUSED },
    { "C24", "AUTH FLOOD",            HB_CAP_REFUSED },
    { "C25", "MESSAGE SPAM",          HB_CAP_REFUSED },    /* no modem, no mail path */
    /* CSI motion: the code is here and it is receive only, but the threshold has
     * never been set in a still room on a board, so it is unproven rather than
     * proven. */
    { "C26", "CSI MOTION",            HB_CAP_UNPROVEN },
    /* Every launcher app carries a row, so no tile and no header chip can show
     * "no claim" for an app that is in the product. The state is the honest one:
     * none of these has run on hardware. */
    { "C27", "GPIO",                  HB_CAP_UNPROVEN },
    { "C28", "SENSORS",               HB_CAP_UNPROVEN },
    { "C29", "DEFENCE MONITOR",       HB_CAP_UNPROVEN },
    { "C30", "ASSESSMENT PLANNER",    HB_CAP_UNVERIFIED },
    { "C31", "ASSET RECON",           HB_CAP_UNVERIFIED },
    { "C32", "FILE BROWSER",          HB_CAP_UNPROVEN },
    { "C33", "EVENT LOG",             HB_CAP_UNPROVEN },
    { "C34", "CONSOLE",               HB_CAP_UNPROVEN },
    { "C35", "SETTINGS",              HB_CAP_UNPROVEN },
};
#define HB_CLAIM_COUNT (sizeof(hb_claims) / sizeof(hb_claims[0]))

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

/* How many claims sit in one state. The launcher prints these counts rather
 * than a hand-written total that drifts away from the table. */
static inline uint16_t hb_claim_count_state(hb_cap_state_t s)
{
    uint16_t n = 0;
    for (uint32_t i = 0; i < HB_CLAIM_COUNT; i++)
        if (hb_claims[i].state == s) n++;
    return n;
}

/* An application does not carry its own claim id: the mapping lives here, next
 * to the register, so adding an app cannot invent a capability state in a
 * screen. An app with no entry makes no capability claim. */
typedef struct { const char *app, *claim; } hb_app_claim_t;
static const hb_app_claim_t hb_app_claims[] = {
    { "wifi",    "C10" },
    { "ble",     "C11" },
    { "subghz",  "C12" },   /* receive path; transmit is C13, not shown on a tile */
    { "nfc",     "C14" },
    { "ir",      "C15" },
    { "gpio",    "C16" },
    { "monitor", "C05" },   /* the coverage duty figure */
    { "csi",     "C26" },
    { "gpio",     "C27" },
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
