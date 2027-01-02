// Qareen core types. No hardware dependencies.
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

/* The pages this build can hold. Its population is the twelve defence modules the survey names
 * (docs/DESIGN, one -watch.md per module; /downloads/qareen-defence-survey-565635fd.md) plus the lab, offensive and system pages that
 * already exist: 25 pages register today and A10, A11 and A12 are still to come, so the number is 28 and not the
 * count of what happens to be written yet. A9: 24 was exactly full, and the twenty-fifth registration was refused with
 * out of memory and dropped - the sweep then drew 'recon' and 'settings' scenes with no page at all, because the table
 * was a page short and nothing said so. When the twelfth module lands, the question is whether a fixed table is still
 * the right answer, not which number to raise it to. */
#define HB_MAX_APPS      28
#define HB_MAX_SUBS      16
#define HB_LOG_RING      160
#define HB_NAME_LEN      24
#define HB_ID_LEN        16
#define HB_TAG_LEN       12
#define HB_MSG_LEN       96

typedef struct lv_obj_t lv_obj_t;   // same typedef LVGL uses, so both can be included

typedef enum {
    HB_OK = 0,
    HB_ERR = -1,
    HB_ERR_PERM = -2,
    HB_ERR_STATE = -3,
    HB_ERR_NOMEM = -4,
    HB_ERR_NO_HW = -5,
    HB_ERR_SCOPE = -6,
    HB_ERR_BUSY = -7,
    HB_ERR_ARG = -8,
    /* The action was allowed and its authorisation record could not be written. Its own code
     * because HB_ERR_PERM sent the operator to the permissions screen for a card that could
     * not take the record - the gate already distinguished the two, and the collapse happened
     * on the way to the UI (Q193). */
    HB_ERR_UNRECORDED = -9,
    /* Q200: an app launch can be refused by six different checks, and four of them were
     * reported as HB_ERR_PERM, whose sentence tells the operator to grant permissions. None of
     * these four is fixed by granting one: the register refuses the class, the manifest
     * disowns or cannot vouch for the running image, and the token in force does not cover the
     * action. A wrong sentence sends the operator to a screen that cannot help. */
    HB_ERR_REGISTER = -10,
    HB_ERR_IMAGE = -11,
    HB_ERR_IMAGE_UNVERIFIED = -12,
    HB_ERR_TOKEN = -13,
    /* Q204: the launch payload did not fit its buffer at the declared maxima (192 characters
     * plus a NUL in 192 bytes), so the check refused and returned HB_ERR_STATE - which the
     * screen renders as "Arm it first" to an operator whose app is already armed. Its own code,
     * so the sentence can say what happened. */
    HB_ERR_PAYLOAD = -14,
    /* Q364 closed: a start hook could not acquire the resource it needs - the radio, held by another app, or a task
     * that would not start. HB_ERR_NO_HW would say the hardware is missing, which sends the operator looking for
     * a fault in a device that has none; this code says the resource was there and someone else had it, and the
     * refusal sentence names which one. */
    HB_ERR_RESOURCE = -15,

    /* Q449 (the audit's narrowing): a record longer than its cap was dropped with no code, no line and no
     * counter - and the builder returned 0 for "too small" and for "bad arguments" alike, so the caller could
     * not tell a full buffer from a programming error. The audit trail is the product: a drop has to be its own
     * answer and it has to be countable. */
    HB_ERR_CAP = -16,

    /* Q202 closed: these were #defines in hb_crypto.h and hb_store.h. A name table in this header
     * could only see them in a translation unit that happened to include both, and the guards
     * it used to test one macro out of each group - so a file that included only this header
     * printed "unrecognised code" for a code it could genuinely receive. One namespace: the
     * table below is complete, a collision is visible in one place, and
     * host/tests/check_codes.py fails if any value repeats or any code here has no name. The
     * comments are the reasons the codes exist. */
    /* a manifest this device cannot read, that names another device, whose signature does not
     * verify, or that names a key this device does not hold */
    HB_ERR_MANIFEST_FORMAT = -20,
    HB_ERR_MANIFEST_TARGET = -21,
    HB_ERR_MANIFEST_SIG = -22,
    HB_ERR_MANIFEST_KEY = -23,
    /* the card names an older build than the one running: an update being undone */
    HB_ERR_MANIFEST_DOWNGRADE = -24,
    HB_ERR_IMAGE_HASH = -25,
    HB_ERR_CHAIN_BROKEN = -26,
    HB_ERR_CHAIN_ORDER = -27,
    HB_ERR_CRYPTO = -28,
    /* Q764/Q765: hb_crypto_sign answered HB_ERR_CRYPTO both when the private key would not parse and when the
     * signature would not be made, so a caller could not tell a key it could not read from a signature it could
     * not produce - and the first manifest signature this project ever made failed with "crypto backend failure"
     * and no way to say which half. Two codes, one cause each. No caller tested for HB_ERR_CRYPTO (they test for
     * HB_OK), so nothing that worked before changes behaviour. */
    HB_ERR_CRYPTO_KEY = -57,
    HB_ERR_CRYPTO_SIGN = -58,
    /* Q765: the third cause inside the same call - the random source a signature needs did not start, so no signature
     * was attempted at all. A suite binary without entropy will always fail this way, and it must say so rather than
     * report a signature it never tried to make. */
    HB_ERR_CRYPTO_RNG = -59,
    /* Item 9b: the management access point came up and the file server did not. It used to share HB_ERR_STATE with
     * every other way the AP-on effect could fail, so the toggle said "failed" and nothing said which half - and the
     * two halves are different repairs (the radio, or the web server). */
    HB_ERR_WEB = -60,
    /* a capture file that is not one this encoder could have written, whose bytes do not hash
     * to the hash they carry, or whose fields do not fit the buffer */
    HB_ERR_CAP_FORMAT = -30,
    HB_ERR_CAP_HASH = -31,
    /* Q376 closed: the card was read and the read failed. It is neither "missing" (the file opened) nor "does not hash to
     * its record" (the bytes never all arrived), and a verifier that reports a read error as a hash mismatch accuses
     * the card of lying when the reader failed - the worst kind of wrong for a device whose product is the trail. */
    HB_ERR_CARD_READ = -53,
    /* Q576: "this build does not implement the operation" is a different fact from "it failed", and the NFC page
     * printed both as one sentence - so a person holding a tag against a reader that answers on I2C was told "no tag"
     * when the firmware never sent a poll. C14 is a STUB and this is the code that says so. */
    HB_ERR_NOT_IMPL = -54,
    /* Q576's other half: the reader answered and the field is empty. That is not a failure of the
     * poll and it is not "this build cannot poll" - it is the one answer a person holding no tag
     * should get, and the sentence they act on is different from both others. */
    HB_ERR_NO_TAG = -55,
    /* The reader was detected on the bus and did not answer inside the window: a wiring, power or
     * baud fact, and not the same as no reader at all. */
    HB_ERR_READER = -56,
    HB_ERR_CAP_ROOM = -32,
    /* Q198 closed: these four were -28..-31, three of which were already taken, so "these bytes are
     * not what they claim" and "this record already exists" were the same integer. -40..-43
     * is a free block, and no call site changed because nothing tests a specific number. */
    HB_ERR_CHAIN_UNLISTED = -40,
    HB_ERR_CHAIN_UNSIGNED = -41,
    HB_ERR_CHAIN_ROLLBACK = -42,
    HB_ERR_ALREADY_RECORDED = -43,
    /* Q207: "nothing is recorded for this case" used to be HB_OK, which the console rendered as
     * "chain ok (head signed)". An empty case is not a verified chain, and the difference is the
     * whole point of the verdict. */
    HB_ERR_NO_RECORDS = -44,
    /* Q209 closed: the chain state is in the old location, inside the directory a rollback removes. */
    HB_ERR_CHAIN_LEGACY = -45,
    /* Q210 closed: there is no record count outside the card, so a rollback cannot be detected. */
    HB_ERR_CHAIN_NOCOUNT = -46,
    /* Q214 closed: a signed head is on the card and this device holds no key for it. Consistent, and
     * unauthenticated here - not broken, and not ok. */
    HB_ERR_CHAIN_UNCHECKED = -47,
    /* Q225 closed: the state at the new path opened and did not parse. It used to be treated as absent, and
     * the good copy in the case directory was deleted on the strength of the open alone. */
    HB_ERR_CHAIN_UNREADABLE = -48,
    /* Q383 closed: the config partition is full, or it was written by a newer build. Both used to send
     * hb_config_init() to nvs_flash_erase() and come back HB_OK, so a wipe looked like a boot.
     * Separate codes because the two are not the same repair and only one of them is data loss. */
    HB_ERR_FULL = -49,
    HB_ERR_VERSION = -50,
    /* A record cannot be written before a case is open: evidence belongs to a case, and a record filed under no
     * case is evidence with nothing to attach it to. Its own code because the refusal that exists today is a
     * directory that happens not to exist - the caller is told "failed" and the operator is told nothing about a
     * case. */
    HB_ERR_NOCASE = -51,
    /* The case is open and the device will not file anything into it: the chain on the card does not agree with the
     * chain this device holds. It is not a verdict on the evidence - the device has established only that it cannot
     * vouch for what it would be adding to. */
    HB_ERR_READONLY = -52,
} hb_result_t;

/* The tree had no code-to-text table anywhere, so every log line printed a bare
 * integer and a reader needed the header open to know what it meant. Static inline because it
 * is a table, not a service: no state, and every code it names is in the enum above, so there
 * is nothing to guard. The default is a deliberate silence: a code added tomorrow without a
 * name reads "unrecognised code" rather than a wrong sentence, and check_codes.py fails the
 * test gate for the missing name, so the silence cannot outlive the commit. */
static inline const char *hb_result_name(hb_result_t r)
{
    switch (r) {
    case HB_OK:                      return "ok";
    case HB_ERR:                     return "failed";
    case HB_ERR_PERM:                return "permission not granted";
    case HB_ERR_STATE:               return "wrong state";
    case HB_ERR_NOMEM:               return "out of memory";
    case HB_ERR_NO_HW:               return "no hardware on this board";
    case HB_ERR_SCOPE:               return "no valid scope";
    case HB_ERR_BUSY:                return "busy";
    case HB_ERR_ARG:                 return "bad argument";
    case HB_ERR_UNRECORDED:          return "the authorisation could not be recorded";
    case HB_ERR_REGISTER:            return "the register refuses this class";
    case HB_ERR_IMAGE:               return "the manifest disowns the running image";
    case HB_ERR_IMAGE_UNVERIFIED:    return "the running image could not be verified";
    case HB_ERR_TOKEN:               return "the scope token does not cover this action";
    case HB_ERR_PAYLOAD:             return "the record for this action did not fit";
    case HB_ERR_MANIFEST_FORMAT:     return "the manifest cannot be read";
    case HB_ERR_MANIFEST_TARGET:     return "the manifest names another device";
    case HB_ERR_MANIFEST_SIG:        return "the manifest signature does not verify";
    case HB_ERR_MANIFEST_KEY:        return "the manifest names a key this device does not hold";
    case HB_ERR_MANIFEST_DOWNGRADE:  return "the card names an older build";
    case HB_ERR_IMAGE_HASH:          return "the image does not hash to the hash it carries";
    case HB_ERR_CHAIN_BROKEN:        return "the chain does not recompute";
    case HB_ERR_CHAIN_ORDER:         return "the records are out of order";
    case HB_ERR_CRYPTO:              return "crypto failed";
    case HB_ERR_CRYPTO_KEY:          return "the private key could not be parsed";
    case HB_ERR_CRYPTO_SIGN:         return "the signature could not be made";
    case HB_ERR_CRYPTO_RNG:          return "the random source did not start";
    case HB_ERR_WEB:                 return "the file server did not start";
    case HB_ERR_CAP_FORMAT:          return "not a capture this encoder could have written";
    case HB_ERR_CAP_HASH:            return "the bytes do not hash to the hash they carry";
    case HB_ERR_CARD_READ:           return "the card could not be read";
    case HB_ERR_NOT_IMPL:            return "not implemented in this build";
    case HB_ERR_NO_TAG:              return "no tag in the field";
    case HB_ERR_READER:              return "the reader did not answer";
    case HB_ERR_CAP_ROOM:            return "a capture field does not fit its buffer";
    case HB_ERR_CHAIN_UNLISTED:      return "an artifact no index line names";
    case HB_ERR_CHAIN_UNSIGNED:      return "no signed head says this device produced these";
    case HB_ERR_CHAIN_ROLLBACK:      return "fewer records than the last count";
    case HB_ERR_NO_RECORDS:          return "nothing is recorded for this case";
    case HB_ERR_CHAIN_LEGACY:        return "the chain state is where a rollback can remove it";
    case HB_ERR_CHAIN_NOCOUNT:       return "no record count outside the card, so a rollback cannot be seen";
    case HB_ERR_CHAIN_UNCHECKED:     return "a signed head is on the card and this device has no key for it";
    case HB_ERR_CHAIN_UNREADABLE:    return "the chain state opened and could not be read";
    case HB_ERR_ALREADY_RECORDED:    return "already recorded (identical bytes)";
    /* Q530: the code was added for a dropped record and given no sentence, so the log line read "unrecognised
     * code" - and the comment beside the default promised check_codes.py would catch that, while check_codes was
     * only reachable from make codes and not from the gate list a push runs. */
    case HB_ERR_CAP:                 return "the record was longer than its buffer";
    case HB_ERR_RESOURCE:            return "the resource this needs is in use";
    case HB_ERR_FULL:                return "the settings partition is full";
    case HB_ERR_VERSION:             return "the settings were written by a newer build";
    case HB_ERR_NOCASE:              return "no case is open, so there is nothing to file this under";
    /* Kept under 80 bytes on purpose: hb_result_name() is copied into fixed status buffers on the pages
     * (app_mission.c's s_last is 80), and a sentence longer than the buffer it lands in is a truncated sentence on the
     * glass. The full sentence, with "the case is open read-only" in front, is the console's and the page row's. */
    case HB_ERR_READONLY:            return "read-only: the chain does not agree with itself, so nothing is filed";
    default:                         return "unrecognised code";
    }
}

typedef enum { HB_LOG_DEBUG = 0, HB_LOG_INFO, HB_LOG_WARN, HB_LOG_ERROR } hb_log_level_t;

typedef enum { HB_APP_STOPPED = 0, HB_APP_RUNNING, HB_APP_BACKGROUND, HB_APP_FAILED } hb_app_state_t;

/* The launcher's groups, in the order its pages run (docs/DESIGN/launcher-groups.md). Four values, in plain English,
 * because the device's rule is plain English: RADIO is what uses a radio, TOOLS is the on-board parts that are not
 * radios, DEFENCE is what watches, SYSTEM is the device's own pages. There is no OFFENSIVE: on 21 Dec the offence was
 * ordered out of this firmware, and the two apps that carried that label - the scope token's own page and a target
 * checked against it - call no radio and no network, so the label was the lie rather than the apps. */
typedef enum { HB_CAT_RADIO = 0, HB_CAT_TOOLS, HB_CAT_DEFENCE, HB_CAT_SYSTEM } hb_app_cat_t;

// Permission bits. Declared by every application manifest, granted by the operator.
#define HB_PERM_STORAGE_R  (1u << 0)
#define HB_PERM_STORAGE_W  (1u << 1)
#define HB_PERM_NET_READ   (1u << 2)
#define HB_PERM_NET_CONFIG (1u << 3)
#define HB_PERM_HW_RF      (1u << 4)
#define HB_PERM_HW_GPIO    (1u << 5)
#define HB_PERM_HW_IR      (1u << 6)
#define HB_PERM_HW_NFC     (1u << 7)
#define HB_PERM_SYS_ADMIN  (1u << 8)
#define HB_PERM_RF_TX      (1u << 9)   // transmitting is separate from reading
#define HB_PERM_ALL        0xFFFFFFFFu

typedef enum {
    HB_EV_NONE = 0,
    HB_EV_DEVICE_CONNECTED,
    HB_EV_DEVICE_DISCONNECTED,
    HB_EV_SCAN_STARTED,
    HB_EV_SCAN_DONE,
    HB_EV_SENSOR_UPDATE,
    HB_EV_APP_CRASHED,
    HB_EV_BATTERY,
    HB_EV_EVIDENCE_SAVED,
    HB_EV_PERM_DENIED,
    /* Q188: a grant published HB_EV_PERM_DENIED, so the listeners the comment promised
     * would have been told that every grant was a refusal. The event says what happened. */
    HB_EV_PERM_CHANGED,
    HB_EV_HW_ERROR,
    HB_EV_SCOPE_CHANGED,
    HB_EV_TICK,
    HB_EV_COUNT,
} hb_ev_type_t;

typedef struct {
    hb_ev_type_t type;
    uint32_t a;
    uint32_t b;
    char text[48];
} hb_event_t;

typedef void (*hb_ev_cb_t)(const hb_event_t *ev, void *ctx);

const char *hb_result_str(hb_result_t r);
