#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

/* The claim register (defect B6). Every user-visible claim the UI can make is an
 * entry here. A string that is not in this table does not ship: review rejects
 * it.
 *
 * A ROW'S PROSE NAMES NO BOARD, NO PIN, NO RADIO PART AND NO FLASH SIZE. needs and
 * why describe what the app does and what it cannot do; which board carries which
 * part is the manifest's to say, and the row that draws a board reads it from the
 * generated profile table. A board fact written in prose here is a second owner of
 * the manifest, and a second owner drifts - the C15 row said two boards carried an
 * IR part when one did, and that sentence was drawn on the device's own
 * Capabilities page. check_claim_prose.py holds the rule mechanically; vague and
 * true beats specific and wrong on a screen the owner reads.
 *
 * The state a screen draws is DERIVED, never stored. An entry records three
 * facts instead of a verdict:
 *
 *   evidence     NONE | SIMULATED | ON HARDWARE
 *   confirmation NONE | READ BACK
 *   decision     BUILT | STUB | GATED | REFUSED | ABSENT
 *
 * D29: this list was the vocabulary before the fifth state and the stub state landed, so the file a reader opens to
 * understand the register described three decisions while the enum has five - and a row declaring STUB or ABSENT
 * looked like a row written against an older header.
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
    HB_CAP_REFUSED,      /* built and declined: the device will not do it */
    HB_CAP_ABSENT,       /* the code is not in this build at all */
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
    HB_DEC_REFUSED,      /* built and refused: the device declines it */
    HB_DEC_ABSENT,       /* the code is not in this build: there is nothing to refuse */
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
    /* What has to be true before the claim can be made, in the code's own words:
     * a permission bit the launch path checks, a scope the gate reads, a module
     * the HAL looks for. It may not name a gate input, a test id or a state that
     * the gate on this row does not actually read. */
    const char *needs;
    /* Why the decision is what it is, naming the function that backs it or the
     * reason there is none. */
    const char *why;
} hb_claim_t;

/* The compact form for a badge beside an app name, where the full word would
 * take the whole cell. Same five states, same vocabulary, shorter spelling; the
 * long form stays on the screen that has room for it. D29: it said "same four" after
 * ABSENT landed, which is the sentence that made the fifth state look unaccounted
 * for in the one file that owns the list. */
static inline const char *hb_cap_state_short(hb_cap_state_t s)
{
    switch (s) {
    case HB_CAP_PROVEN:     return "PROVEN";
    case HB_CAP_UNVERIFIED: return "UNVER";
    case HB_CAP_UNPROVEN:   return "UNPROV";
    case HB_CAP_REFUSED:    return "REFUSED";
    case HB_CAP_ABSENT:     return "ABSENT";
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
    case HB_CAP_ABSENT:     return "NOT PRESENT";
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
    case HB_DEC_ABSENT:  return "ABSENT";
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
 * The ninth and tenth arguments are prose, and they are held to the code: the
 * needs sentence may only name an input the path behind that row actually reads
 * (a permission bit the launch path checks, a scope the gate asks for, a module
 * the HAL looks for), and the why sentence names the function that backs the
 * decision or the reason there is none. A sentence that promises a gate input
 * this row does not read is a lie the next reader cannot check.
 *
 * C13 SUB-GHZ TX left this table once, when nothing implemented it and nothing
 * refused it either. It is back, and it is an ABSENT row rather than a REFUSED one
 * (D29): the gate maps radio transmit to it and D54 refuses transmission on that
 * band, but this build has no transmitter at all, so the honest decision is that the
 * code is not here - a refusal would claim a device that declines something it could
 * do. What it must not be is missing: the gate would then point at an id that does
 * not exist.
 *
 * C27 is not here: it was a second GPIO row, and hb_claim_for_app() returned C16
 * first, so C27 could never be reached. Both moves are recorded in
 * docs/FEATURE-INVENTORY.md. */
#define HB_CLAIM_LIST(X)                                                                     \
    /* launcher */                                                                          \
    X("C01", "RECORD WRITTEN",      HB_DEC_BUILT, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL, \
      "an offensive app's launch: only that path writes one", \
      "hb_app_launch() writes authorisation.log through hb_evidence_write() before an offensive app starts and refuses the launch when that write fails, so a device with no card cannot start one silently; a passive app writes nothing.")   \
    X("C02", "NO SCOPE SET",        HB_DEC_BUILT, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL, \
      "nothing: it is the word for having installed no scope", \
      "hb_widgets.c draws it: the status strip asks hb_scope_confirmed() and hb_scope_active() and prints the range, AWAITING CONFIRM, or the words NO SCOPE, so this row's three words name that last state on this page, not what the strip prints.")   \
    X("C03", "INSTALLED",           HB_DEC_BUILT, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL, \
      "nothing: it lists what this build registered", \
      "the launcher's tiles come from the app registry (hb_app_count); an app that is not compiled in is not listed.")   \
    X("C04", "SHARED RADIO",        HB_DEC_BUILT, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL, \
      "the radio arbiter: one owner of the module at a time", \
      "one 2.4 GHz module is time-shared, so the status bar prints the owner from hb_hal_radio_owner() and no screen claims both radios.")   \
    X("C05", "SYSTEM STATUS",       HB_DEC_BUILT, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL, \
      "the state the SoC reports: no scope, no grant", \
      "app_monitor.c draws eight rows: five are formatted by hb_stat_fmt from hb_sys_state(), Uptime comes from the same state's uptime_s, and Radio and Events dropped read the radio and the event queue - six read hb_sys_state() and three bypass hb_stat_fmt, and a reading with no source is drawn -- instead of zero.")   \
    /* capabilities */                                                                      \
    X("C10", "WI-FI SCAN",          HB_DEC_BUILT, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL, \
      "HB_PERM_NET_READ, which the Wi-Fi Lab declares, and a radio lease", \
      "hb_hal_wifi_scan() is passive since D88: it listens and sends no probe. No scope is asked for because it acts on nothing.")   \
    X("C11", "BLE SCAN",            HB_DEC_BUILT, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL, \
      "HB_PERM_NET_READ, which the BLE Lab declares, and a radio lease", \
      "hb_hal_ble_scan() is passive since D88: it never answers an advertiser, so a device that only replies to a scan request is not seen.")   \
    X("C12", "SUB-GHZ RX",          HB_DEC_STUB, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL, \
      "a sub-GHz radio on the SPI bus: hb_hal_board probes the chip's VERSION register and reports the module when it answers, and hb_hal_subghz_present() answers that probe - so on a board with a working radio it is true. There is no receive path in this build", \
      "the app draws module status and nothing else. No frame path is written, so the claim is the absence of a receiver, not a receive.")   \
    X("C13", "SUB-GHZ TRANSMIT",    HB_DEC_ABSENT, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL, \
      "nothing reaches it: the register is read before any other input", \
      "radio transmit maps to this row, so hb_gate_eval() returns REFUSED_REGISTER before it looks at a scope, a token or a grant (D54).") \
    X("C14", "NFC READ UID",        HB_DEC_STUB, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL, \
      "HB_PERM_HW_NFC and an NFC reader on the I2C bus: hb_hal_nfc_poll() now sends InListPassiveTarget and parses the answer (hb_pn532.c), so the path exists - and nothing in this tree has run it against a reader, so the read is compile-verified and harness-driven only, which is what keeps the row STUB", \
      "the app draws the reader's state, the button, and the uid it read. On the host harness the tag is scripted from HB_FAKE_NFC_UID, so a frame shows the conversation and not a tag on a desk.")   \
    X("C15", "IR TRANSMIT",         HB_DEC_STUB, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL, \
      "the board whose manifest declares HB_DEV_IR gets the IR Lab, because hb_caps.c gates it on that bit, and no driver exists on any board: hb_hal_ir_present() returns a constant false and hb_hal_ir_send_nec() records HB_ERR_NO_HW, so nothing is emitted anywhere", \
      "the app draws the Lab and its rows. The transmit path exists - hb_hal_ir_send_nec() builds the pulse train and asks the gate for it - and it ends in HB_ERR_NO_HW on every board because hb_hal_ir_present() is false, so nothing is emitted; the claim is the absence of a driver, not of a path. IR is the only transmit this build carries: the radio does not transmit at all, and the emitter would only when a board carries the part.")   \
    X("C16", "GPIO",                HB_DEC_BUILT, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL, \
      "HB_PERM_HW_GPIO, which the GPIO app declares", \
      "hb_hal_gpio_write() drives one pin and hb_hal_gpio_read() reads it back; the read is what the row shows, not the write.")   \
    /* refused: register B1, file 11 and DECISIONS. A refusal is a promise to the
     * user, so it stays in the table even though no code exists. */                         \
    /* UI-COPY-01 item 1: the sentence under the title is read by a person on the glass, so it names nothing from the
     * source. The audit detail it used to carry lives here: no function implements this, and hb_gate_eval() returns
     * REFUSED_REGISTER for the deauth class (register B1, D54). */                            \
    X("C17", "DEAUTH",              HB_DEC_ABSENT, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL, \
      "nothing unlocks it", \
      "Nothing here sends a deauthentication frame.") \
    X("C18", "JAMMING",             HB_DEC_ABSENT, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL, \
      "nothing unlocks it", \
      "no function implements it. The jam class is refused by the register whatever the operator holds.") \
    X("C19", "CREDENTIAL CAPTURE",  HB_DEC_ABSENT, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL, \
      "nothing unlocks it", \
      "no function implements it. Capturing a password is refused rather than gated, because the person it belongs to never consented.") \
    /* evidence */                                                                          \
    /* Q308 closed: the axes said NONE, and the enum says NONE is "nothing has observed this: no board, no \
     * harness". The chain is exercised against the host harness - hb_chain_verify by test_crypto.c and \
     * hb_evidence_verify, the console's own path, by test_chain_legacy.c, test_chain_no_key.c and \
     * test_chain_legacy_kept.c - so the axis is SIMULATED, which is the truth, and the read-back axis stays \
     * NONE because nothing on this device reads the chain back after a write. No board has run either. */ \
    X("C20", "EVIDENCE CHAIN",      HB_DEC_BUILT, HB_EVID_SIMULATED, HB_RB_NONE, 0, NULL, NULL, \
      "a writable store for the record, a clock to date it, and the sealing key it is written under - on every device that exists, the key is what stops the first write", \
      "hb_chain_append() hash-links each record. hb_evidence_verify() recomputes the chain from the card, re-hashes every artifact, checks the index against it and compares the result with the saved head, and the console's verify command runs it (hb_console.c:479-481) - on demand only: nothing verifies on the write path or when a case is opened. The path is exercised against the host harness (test_crypto.c holds hb_chain_verify to an intact, a reordered, a truncated and a tampered chain; test_chain_legacy.c, test_chain_no_key.c and test_chain_legacy_kept.c run hb_evidence_verify), so the evidence axis is SIMULATED and not NONE; no board has run it, and nothing reads the chain back after a write, so the read-back axis is NONE.")   \
    X("C21", "TIMESTAMP ANCHOR",    HB_DEC_ABSENT, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL, \
      "nothing: no anchor exists to read", \
      "the device has no time source it can prove to anyone else, so a timestamp is refused rather than claimed as anchored.") \
    /* Spam and flooding (D74). Refused rather than gated: the interference lands
     * on people who did not consent, and a scope naming one BSSID cannot bound
     * airtime that every device in range shares. Reasons in file 12.5, file 11
     * art. 21 and the DECISIONS entry. */                                                 \
    X("C22", "BEACON FLOOD",        HB_DEC_ABSENT, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL, \
      "nothing unlocks it", \
      "airtime is shared with devices that did not consent, so D74 refuses the flood class instead of gating it.") \
    X("C23", "PROBE FLOOD",         HB_DEC_ABSENT, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL, \
      "nothing unlocks it", \
      "the same airtime reason as C22: a scope naming one BSSID cannot bound a flood that every nearby device hears.") \
    X("C24", "AUTH FLOOD",          HB_DEC_ABSENT, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL, \
      "nothing unlocks it", \
      "the same airtime reason as C22: no scope can bound the interference this lands on other people's devices.") \
    X("C25", "MESSAGE SPAM",        HB_DEC_ABSENT, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL, \
      "nothing: the tree has no modem and no mail path", \
      "no radio in the tree could send a message and no path could address one, so the claim is ABSENT: there is nothing here to refuse, and a refusal would claim a device that declines something it could do (D34).") \
    /* CSI motion: the code is here and it is receive only, but the threshold has
     * never been set in a still room on a board. */                                       \
    X("C26", "CSI MOTION",          HB_DEC_BUILT, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL, \
      "a Wi-Fi link that yields CSI, and a baseline taken in the room", \
      "hb_hal_wifi_csi() feeds app_csi.c, which compares the metric against a baseline. It is receive only, and the threshold has never been set on a board.")   \
    /* Every launcher app carries a row, so no tile and no header chip can show
     * "no claim" for an app that is in the product. */                                     \
    X("C28", "SENSORS",             HB_DEC_BUILT, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL, \
      "a driver in the table for the chip the board carries", \
      "app_sensors.c draws one row per sensor the driver table claims, from hb_hal_sensor_read(i), or the chip name and the reason it is absent.")   \
    X("C29", "DEFENCE MONITOR",     HB_DEC_BUILT, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL, \
      "monitor mode on the radio, which the arbiter has to grant", \
      "hb_hal_wifi_promiscuous() hands frames to app_defense.c, which counts beacons and deauths and sends nothing.")   \
    X("C30", "ASSESSMENT PLANNER",  HB_DEC_GATED, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL, \
      "HB_PERM_STORAGE_W, which the app declares: it opens scopes and writes the record", \
      "hb_scope_begin() and hb_scope_end() open and close one, hb_scope_install_token() and hb_scope_install_token_file() confirm it, and hb_evidence_write() writes the record. It needs no scope of its own, because a scope cannot be created from inside one.")   \
    /* UI-COPY-01 item 1: audit detail moved out of the drawn sentence - the launch path in hb_app.c asks
     * hb_gate_check(HB_EFFECT_SCOPED_APP) for a scope-gated app (hb_app.c:90-93), and app_recon.c itself has no gate
     * call: it asks the scope per candidate, hb_scope_contains() to draw a row and hb_scope_allows() when one is
     * pressed. The list is fixed, not enumerated, and each candidate is passed as four wire-order bytes, the same form
     * the token's CIDR is held in (audit Q07, fixed). */                                     \
    X("C31", "ASSET RECON",         HB_DEC_GATED, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL, \
      "a confirmed scope whose token names this action and an armed launch", \
      "the launch asks the app gate for the scoped-app effect before an app starts; this page asks the scope for each candidate - once to draw each row, and again when one is pressed - and a target outside the scope is refused. It declares no network permission, because it reads no network; the page that reads one declares it the day it has a path to read.")   \
    X("C32", "FILE BROWSER",        HB_DEC_BUILT, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL, \
      "HB_PERM_STORAGE_R and a mounted volume", \
      "list_dir() reads the storage root; with no card the page says so instead of drawing an empty directory.")   \
    X("C33", "EVENT LOG",           HB_DEC_BUILT, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL, \
      "HB_PERM_STORAGE_R; the ring itself lives in RAM", \
      "hb_log_write() keeps a bounded ring and hb_log_get() reads it. Nothing in the log leaves the device.")   \
    X("C34", "CONSOLE",             HB_DEC_BUILT, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL, \
      "a serial line on UART0: the console starts at boot, before any grant", \
      "hb_console_start() runs a compiled-in command set - the one `help` prints, and the set the console's own dispatch answers, held together by check_console.py - from boot. No shell escape, no loaded binary.")   \
    X("C35", "SETTINGS",            HB_DEC_BUILT, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL, \
      "nothing beyond the device", \
      "hb_config_set_*() writes preferences to NVS and the screen reads them back through the same calls.")   \
    X("C36", "WI-FI JOIN",          HB_DEC_GATED, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL, \
      "HB_PERM_NET_CONFIG, which an operator grants, and a scope token that covers the join", \
      "hb_netmgr_join_bssid() asks the gate for HB_EFFECT_WIFI_JOIN and gives the radio back on every path. The device associates with a network the operator named - it is a client of a network that already exists, not a transmitter, which is why the row is not C13. Nothing has run it on a board, so the association is never read back.")   \
    X("C37", "WI-FI ACCESS POINT",  HB_DEC_GATED, HB_EVID_NONE, HB_RB_NONE, 0, NULL, NULL, \
      "HB_PERM_NET_CONFIG, which an operator grants, and a scope token that covers the access point", \
      "hb_netmgr_ap_start() asks the gate for HB_EFFECT_WIFI_AP and returns the gate's own decision, so a refusal names the bit to grant instead of blaming a busy radio. The access point is how the file-transfer page is reached, so this row is the door the transfer page stands behind; it is off until an operator grants the bit, and the console is the path that installs the first token.")

#define HB_CLAIM_ROW(id, text, dec, ev, conf, has_rec, test, hw, needs, why)                     \
    { id, text, dec, ev, conf, test, hw, needs, why },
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
#define HB_CLAIM_CHECK(id, text, dec, ev, conf, has_rec, test, hw, needs, why)                 \
    _Static_assert(sizeof(needs) > 1, id ": the needs sentence is empty");                        \
    _Static_assert(sizeof(why) > 1, id ": the why sentence is empty");                            \
    _Static_assert(!((ev) == HB_EVID_ON_HARDWARE && !(has_rec)),                                  \
                   id ": ON HARDWARE requires a named test and a named board");                 \
    _Static_assert(!((conf) == HB_RB_READ_BACK && (ev) == HB_EVID_NONE),                        \
                   id ": READ BACK requires something to have been observed");                  \
    _Static_assert(!((dec) == HB_DEC_REFUSED && (ev) != HB_EVID_NONE),                            \
                   id ": a refused capability cannot carry evidence");                             \
    _Static_assert(!((dec) == HB_DEC_ABSENT && (ev) != HB_EVID_NONE),                             \
                   id ": a capability whose code is absent cannot carry evidence");            \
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
    if (c->decision == HB_DEC_ABSENT) return HB_CAP_ABSENT;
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
        snprintf(buf, n, "observed: %s (%s on %s)  confirmation: %s  decision: %s",
                 hb_evidence_name(c->evidence), c->test_id, c->hardware,
                 hb_confirm_name(c->confirm), hb_decision_name(c->decision));
    else if (c->evidence == HB_EVID_NONE && c->confirm == HB_RB_NONE) {
        /* UI-COPY-01 item 2: "observed: NONE  confirmation: NONE" is a form with two blanks in it, read by a
         * person, not a record with two empty fields. The same two facts are said as words.
         *
         * And the decision line is drawn only where it says something the state chip does not: the chip already
         * names the state (UNPROVEN, REFUSED, ...), so a page whose decision word is the same word printed the fact
         * twice, which is the shape Q629 (closed) is about. Where the two differ - a GATED decision under an UNPROVEN chip -
         * the line earns its place and stays. */
        const char *chip = hb_cap_state_name(hb_claim_state(c));
        const char *dec = hb_decision_name(c->decision);
        if (chip && dec && strcmp(chip, dec) == 0) snprintf(buf, n, "nothing observed  not confirmed");
        else snprintf(buf, n, "nothing observed  not confirmed\ndecision: %s", dec);
    }
    else
        snprintf(buf, n, "observed: %s  confirmation: %s  decision: %s",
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
