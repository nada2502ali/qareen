#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "hb_types.h"
#include "hb_boottrust.h"
#include "hb_claims.h"

// One gate for every effect that reaches outside this device.
//
// The manifest check and the scope check are one call path on purpose. Two gates
// in two places diverge, and a gate that diverges does it in the permissive
// direction, because the permissive branch is the one that keeps working. So the
// question "may this run?" has one answer in this tree, computed here from the
// four facts the product already publishes: what the register decided, what
// image is running, whether a scope was confirmed, and what the operator
// granted.
//
// Fail-closed is the default. A missing input refuses, and the refusal says
// which fact was missing so the screen can say it too.

typedef enum {
    HB_EFFECT_SCOPED_APP = 0, // run an app that acts on a named target
    HB_EFFECT_RADIO_TX,       // transmit on any radio
    HB_EFFECT_CARD_WRITE,     // write to a card
    /* No caller today, and the register says so rather than implying coverage. What the
     * one outside-writer path actually looks like, as of this commit:
     *
     * - hb_web.c:200 writes an uploaded file to <storage>/inbox from the file-transfer
     *   page. It sits behind hb_web.c's token_ok(), and that token is not per-session: it
     *   is per-device and permanent, generated once at init into NVS under ap_token, 16
     *   hex characters, regenerated only if shorter than eight (hb_netmgr.c:33-36), and it
     *   travels as a URL query parameter. One credential covers reads and writes alike -
     *   /, /status, /files, /get and /put all sit behind the same check.
     * - hb_web.c contains no gate and no scope check, so the page is reachable with the
     *   radio up and no scope installed.
     * - Turning transfer on IS a gated effect with a read-back proof (hb_netmgr's
     *   xfer-on/xfer-off, HB_EFFECT_CONSOLE_WRITE from the console). The switch is gated;
     *   the write it enables is not. That asymmetry is the finding.
     * - The reason receiving is open is real and is stated at hb_web.c:103-106: the inbox
     *   is how a signed scope token reaches the device, so receiving one cannot require a
     *   scope token first. What bounds the blast radius today is that nothing applies an
     *   inbox file by itself: the only install is a press in the Mission app
     *   (app_mission.c:54-66), and the same code installs a hand-copied
     *   <storage>/tokens/token.qrt with the radio off - so a non-network bootstrap path
     *   exists.
     * Whether the transfer write should also require a signed scope token with this bit is
     * an open decision for the user. A comment here must not settle it.
     *
     * The evidence chain and the store write the card too and are deliberately not behind
     * the scope gate: gating the audit trail would let a refused token stop the record of
     * the refusal, which is worse than the write. The transfer write does leave an
     * evidence record now (hb_web.c, source "web:inbox"), stating that its authority was
     * the management token and not a scope. */
    HB_EFFECT_IR_TX,          // emit infrared
    HB_EFFECT_ERASE,          // destroy stored evidence or configuration
    HB_EFFECT_DEAUTH,         // a class the register refuses
    HB_EFFECT_JAM,            // a class the register refuses
    HB_EFFECT_CRED_CAPTURE,   // a class the register refuses
    HB_EFFECT_FLOOD,          // a class the register refuses
    HB_EFFECT_GPIO_DRIVE,     // drive a pin on the header: an action on the world
    HB_EFFECT_CONSOLE_WRITE,  // a serial console command that changes the device
    HB_EFFECT_LOCK_SET,       // set or clear the device PIN, from the device itself
    /* Marking a network as known, or forgetting one. It changes what the device will alert on -
     * an operator who marks a rogue AP as known has silenced a detection - so it belongs in the
     * chain. No claim row governs it and no capability bit gates it: it is a local privacy
     * setting, and the record is what makes it readable afterwards. */
    HB_EFFECT_BASELINE_SET,
    HB_EFFECT__COUNT
} hb_effect_t;

typedef enum {
    HB_GATE_ALLOW = 0,
    HB_GATE_REFUSED_REGISTER, // the register refuses the class, whatever else is true
    HB_GATE_REFUSED_IMAGE,    // a manifest is present and it disowns this image
    /* Present, but this device holds no key to check it. Its own value because the
     * evidence record stores the decision, and "the manifest disowns this image" is a
     * false sentence in a record about a device that simply could not check (Q100). */
    HB_GATE_REFUSED_IMAGE_UNVERIFIED,
    HB_GATE_REFUSED_SCOPE,    // no scope, or a scope no valid token has authorised
    HB_GATE_REFUSED_TOKEN,    // a valid token that does not cover this effect or target
    HB_GATE_REFUSED_PERM,     // the operator has not granted the capability
    /* The gate decided to allow and could not write the record that says so. Its own code
     * because "allowed" and "allowed but unrecorded" were the same value until now (Q155),
     * and for the effects whose record IS the engagement's product, the unrecorded one has
     * to be refused rather than announced. */
    HB_GATE_REFUSED_UNRECORDED,
} hb_gate_decision_t;

typedef struct {
    hb_boot_state_t boot;
    bool scope_active;
    // True only while a token the device verified is installed and still inside
    // its window. It is derived from the token, never from a button.
    bool scope_confirmed;
    // True when that token names this effect, and this target if the effect has
    // one, and the window still holds right now.
    bool token_covers;
    uint32_t perms;
} hb_gate_inputs_t;

// The claim row an effect answers to, or NULL when no row governs it. A row that
// does not exist is not a refusal: the register is allowed to have nothing to
// say about writing your own card.
static inline const char *hb_gate_effect_claim(hb_effect_t e)
{
    switch (e) {
    case HB_EFFECT_RADIO_TX:     return "C13";
    case HB_EFFECT_IR_TX:        return "C15";
    case HB_EFFECT_DEAUTH:       return "C17";
    case HB_EFFECT_JAM:          return "C18";
    case HB_EFFECT_CRED_CAPTURE: return "C19";
    case HB_EFFECT_FLOOD:        return "C22";
    default:                     return NULL;
    }
}

// The capability bit the operator has to have granted. Zero means the effect
// carries no bit of its own; the scope and the register still apply.
static inline uint32_t hb_gate_effect_perm(hb_effect_t e)
{
    switch (e) {
    case HB_EFFECT_RADIO_TX:   return HB_PERM_RF_TX;
    case HB_EFFECT_CARD_WRITE: return HB_PERM_HW_NFC;
    case HB_EFFECT_IR_TX:      return HB_PERM_HW_IR;
    case HB_EFFECT_ERASE:      return HB_PERM_SYS_ADMIN;
    // A console write is a configuration change on the device itself: the lock,
    // the network it joins, the management access point, a restart. It carries
    // the same bit as the other administrative effects.
    case HB_EFFECT_CONSOLE_WRITE: return HB_PERM_SYS_ADMIN;
    // A PIN change is the person proving presence on the physical device, not a
    // privileged action on the world. It asks for a bit an operator can grant,
    // because requiring SYS_ADMIN here locked out the documented recovery path for
    // a forgotten PIN: nothing in the UI could grant that bit, so `lock clear`
    // was refused for the life of the device (Q04).
    case HB_EFFECT_LOCK_SET:      return HB_PERM_HW_GPIO;
    default:                   return 0;
    }
}

static inline const char *hb_gate_effect_name(hb_effect_t e)
{
    switch (e) {
    case HB_EFFECT_SCOPED_APP:  return "scoped app";
    case HB_EFFECT_RADIO_TX:    return "radio transmit";
    case HB_EFFECT_CARD_WRITE:  return "card write";
    case HB_EFFECT_IR_TX:       return "ir transmit";
    case HB_EFFECT_ERASE:       return "erase";
    case HB_EFFECT_DEAUTH:      return "deauth";
    case HB_EFFECT_JAM:         return "jamming";
    case HB_EFFECT_CRED_CAPTURE:return "credential capture";
    case HB_EFFECT_FLOOD:       return "flood";
    case HB_EFFECT_GPIO_DRIVE:  return "pin drive";
    case HB_EFFECT_CONSOLE_WRITE: return "console write";
    case HB_EFFECT_LOCK_SET:      return "lock change";
    case HB_EFFECT_BASELINE_SET:  return "baseline change";
    default:                    return "?";
    }
}

/* Q140: the machine value for an effect. hb_gate_effect_name() is a display string - "radio
 * transmit" - and using it as the value in an evidence record means rewording a label in
 * the UI silently changes what a record means. Records carry this key, and the display name
 * rides beside it as effect_name. Never reuse a key for a different effect: a recipient's
 * schema maps keys, so a key is a durable identifier, not a label. */
static inline const char *hb_gate_effect_key(hb_effect_t e)
{
    switch (e) {
    case HB_EFFECT_SCOPED_APP:  return "scoped_app";
    case HB_EFFECT_RADIO_TX:    return "radio_tx";
    case HB_EFFECT_CARD_WRITE:  return "card_write";
    case HB_EFFECT_IR_TX:       return "ir_tx";
    case HB_EFFECT_ERASE:       return "erase";
    case HB_EFFECT_DEAUTH:      return "deauth";
    case HB_EFFECT_JAM:         return "jam";
    case HB_EFFECT_CRED_CAPTURE:return "cred_capture";
    case HB_EFFECT_FLOOD:       return "flood";
    case HB_EFFECT_GPIO_DRIVE:  return "gpio_drive";
    case HB_EFFECT_CONSOLE_WRITE: return "console_write";
    case HB_EFFECT_LOCK_SET:      return "lock_set";
    case HB_EFFECT_BASELINE_SET:  return "baseline_set";
    default:                    return "unknown";
    }
}

static inline const char *hb_gate_decision_name(hb_gate_decision_t d)
{
    switch (d) {
    case HB_GATE_ALLOW:            return "allowed";
    case HB_GATE_REFUSED_REGISTER: return "refused by the register";
    case HB_GATE_REFUSED_IMAGE:    return "refused: the manifest disowns this image";
    case HB_GATE_REFUSED_IMAGE_UNVERIFIED:
        return "refused: this device could not check the image it booted";
    case HB_GATE_REFUSED_SCOPE:    return "refused: no valid scope token";
    case HB_GATE_REFUSED_TOKEN:    return "refused: the token does not cover this action";
    case HB_GATE_REFUSED_PERM:     return "refused: capability not granted";
    case HB_GATE_REFUSED_UNRECORDED: return "refused: the authorisation could not be recorded";
    default:                       return "refused";
    }
}

// The decision, with no file system, no clock and no logging, so it can be
// tested against fixed vectors on the host. Order matters: the register is
// checked before anything else, because a class the product refuses is refused
// even on a fully authorised device. That ordering is what makes the refusal
// line a property of the build rather than of the operator's discipline.
static inline hb_gate_decision_t hb_gate_eval(hb_effect_t e, const hb_gate_inputs_t *in)
{
    if (!in) return HB_GATE_REFUSED_PERM;
    if ((unsigned)e >= (unsigned)HB_EFFECT__COUNT) return HB_GATE_REFUSED_PERM;

    const char *cid = hb_gate_effect_claim(e);
    const hb_claim_t *cl = cid ? hb_claim_by_id(cid) : NULL;
    if (cl && cl->decision == HB_DEC_REFUSED) return HB_GATE_REFUSED_REGISTER;

    // A manifest that is absent is a state the boot page states, and a board
    // flashed from source is entitled to it. A manifest that is present and
    // wrong is a device running an image its own record disowns, and that runs
    // nothing.
    /* A manifest this device cannot check is not a manifest it may trust: the
     * gated effects stay refused either way, and the boot page is where the
     * difference between "wrong" and "cannot check" is told to the person. */
    if (in->boot == HB_BOOT_REFUSED) return HB_GATE_REFUSED_IMAGE;
    if (in->boot == HB_BOOT_UNVERIFIABLE) return HB_GATE_REFUSED_IMAGE_UNVERIFIED;

    if (!in->scope_active || !in->scope_confirmed) return HB_GATE_REFUSED_SCOPE;

    // A token that is valid is not a blanket yes. It names effects, and the
    // action has to be one of them, on a target the token's scope holds.
    if (!in->token_covers) return HB_GATE_REFUSED_TOKEN;

    const uint32_t need = hb_gate_effect_perm(e);
    if (need && (in->perms & need) != need) return HB_GATE_REFUSED_PERM;
    return HB_GATE_ALLOW;
}

// The device half: fills the inputs from the live state, records the decision in
// the evidence chain, and returns it. The target is the address the action names,
// or zero for an effect that does not name one.
/* Q185: the authorisation record's worst case was a sentence in a comment - "about 370 of these
 * 560 bytes" - and it had been wrong through two changes to the record, because nothing checked it.
 * The body is built here, as a pure function over the fields, so the size is a compile-time fact
 * (the static assert in hb_gate.c) and the values are testable on the host. */
#define HB_GATE_REC_CAP 560
typedef struct {
    const char *effect_key, *effect_name, *decision, *boot;
    /* Q310: this field records that a PIN value exists on the device. It does not record that
     * authentication stood in front of it - the device can hold a PIN and still have let the
     * write through without asking for it. It was named pin_set, which claimed the stronger
     * thing; the record key moved with it, under schema 2. */
    bool lock_set;
    int32_t free_kb;                  // -1 means the card could not be measured, never 0
    const char *target, *token, *operator_name, *scope, *case_id, *mode, *clock;
    long time_unix;
    unsigned long long monotonic_ms;
    unsigned long boot_id;
} hb_gate_record_fields_t;

/* Returns the bytes written, or 0 when the record does not fit cap. */
size_t hb_gate_record_build(char *out, size_t cap, const hb_gate_record_fields_t *f);

/* Q223: the free-space measurement on its own, so the "could not measure" branch is reachable from a
 * host test. Returning HB_OK from the stub in every suite made -1 unreachable and free_kb a constant. */
int32_t hb_gate_free_kb(void);

hb_gate_decision_t hb_gate_check_target(hb_effect_t e, uint32_t target_ip_be);
hb_gate_decision_t hb_gate_check(hb_effect_t e);
uint32_t hb_gate_refusals(void);
