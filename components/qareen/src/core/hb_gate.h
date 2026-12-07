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
    HB_EFFECT_IR_TX,          // emit infrared
    HB_EFFECT_ERASE,          // destroy stored evidence or configuration
    HB_EFFECT_DEAUTH,         // a class the register refuses
    HB_EFFECT_JAM,            // a class the register refuses
    HB_EFFECT_CRED_CAPTURE,   // a class the register refuses
    HB_EFFECT_FLOOD,          // a class the register refuses
    HB_EFFECT_GPIO_DRIVE,     // drive a pin on the header: an action on the world
    HB_EFFECT_CONSOLE_WRITE,  // a serial console command that changes the device
    HB_EFFECT_LOCK_SET,       // set or clear the device PIN, from the device itself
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
    default:                    return "?";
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
hb_gate_decision_t hb_gate_check_target(hb_effect_t e, uint32_t target_ip_be);
hb_gate_decision_t hb_gate_check(hb_effect_t e);
uint32_t hb_gate_refusals(void);
