#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "hb_types.h"
#include "hb_boottrust.h"
#include "hb_claims.h"
#include "hb_effect_id.h"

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



/* The authority a caller offers the gate. The difference is the whole of Q353 closed: a scope token is minted
 * for one engagement and covers named effects on a named target; the management token is the device's own
 * per-device credential for the transfer page. A record that says which one allowed an action is the
 * difference between "the gate approved this" and "the HTTP path decided for itself". */
typedef enum {
    HB_AUTH_NONE = 0,
    HB_AUTH_SCOPE_TOKEN = 1u << 0,
    HB_AUTH_MANAGEMENT_TOKEN = 1u << 1,
    /* Q447: an authority that is not a credential. Passive use of a radio - listening, scanning, sensing -
     * acts on nothing and names no target, so there is nothing for a scope to judge and nothing for a token
     * to name. It still needs a class, because "allowed because nothing applies" is a decision the gate has
     * to make and record in one place. Before this it was made in hb_radio.c, which skipped the gate for a
     * receive and wrote the record itself, so what an app was allowed to do with a radio depended on which
     * file called: the gate's answer for listening existed only in a comment. An effect declares this class
     * and only an effect that declares it accepts it, so offering it anywhere else is the wrong authority,
     * refused by the same row of the table that accepts the other two. */
    HB_AUTH_PASSIVE = 1u << 2,
    /* Q591 closed: the person at the device, proved by the lock rather than claimed - the same proof the
     * console's own writes rest on. It is a fourth bit rather than HB_AUTH_NONE because an effect may accept
     * it beside a credential, and HB_AUTH_NONE is 0: a mask cannot say "presence or the management token".
     * A disjunction is only safe because the record names which one allowed the action, so an auditor
     * counting card writes by authority can see whether the token path has quietly become the only path. */
    HB_AUTH_PRESENCE = 1u << 3,
} hb_authority_t;

/* Which authorities each effect accepts, as data with one row per effect. HB_EFFECT_AUTH_ROWS is counted
 * from this list and asserted against HB_EFFECT__COUNT, so an effect added to the enum without a row here
 * does not compile. A table that silently accepts nothing - or silently accepts everything - is how a gate
 * stops being a decision, and a runtime default is exactly that silence. A row of HB_AUTH_NONE is a
 * declaration: the class is refused by the register before any authority is read, or the effect's
 * authority is not a token at all (LOCK_SET is proved by the person holding the device). */
#define HB_EFFECT_AUTH_LIST(X)                                          \
    X(SCOPED_APP,    HB_AUTH_SCOPE_TOKEN)                               \
    X(RADIO_TX,      HB_AUTH_SCOPE_TOKEN)                               \
    X(CARD_WRITE,    HB_AUTH_PRESENCE | HB_AUTH_MANAGEMENT_TOKEN)      \
    X(CARD_READ,     HB_AUTH_MANAGEMENT_TOKEN)                          \
    X(CARD_LIST,     HB_AUTH_MANAGEMENT_TOKEN)                          \
    X(NET_PROBE,     HB_AUTH_SCOPE_TOKEN)                               \
    X(IR_TX,         HB_AUTH_SCOPE_TOKEN)                               \
    X(ERASE,         HB_AUTH_SCOPE_TOKEN)                               \
    X(DEAUTH,        HB_AUTH_NONE)                                      \
    X(JAM,           HB_AUTH_NONE)                                      \
    X(CRED_CAPTURE,  HB_AUTH_NONE)                                      \
    X(FLOOD,         HB_AUTH_NONE)                                      \
    X(GPIO_DRIVE,    HB_AUTH_SCOPE_TOKEN)                               \
    X(CONSOLE_WRITE, HB_AUTH_NONE)                               \
    X(LOCK_SET,      HB_AUTH_NONE)                                      \
    X(BASELINE_SET,  HB_AUTH_SCOPE_TOKEN)                               \
    X(RADIO_RX,      HB_AUTH_PASSIVE)                                   \
    X(WIFI_JOIN,     HB_AUTH_SCOPE_TOKEN)                               \
    X(WIFI_AP,       HB_AUTH_SCOPE_TOKEN)

#define HB_EFFECT_AUTH_ROW(name, auth) +1
enum { HB_EFFECT_AUTH_ROWS = 0 HB_EFFECT_AUTH_LIST(HB_EFFECT_AUTH_ROW) };
#undef HB_EFFECT_AUTH_ROW

/* The machine key for the authority a caller offered, for the record. A record that said only
 * "allowed" could not answer which of the two authorities allowed it, and for the one effect that
 * accepts both (the card write) that is the whole question. */
static inline const char *hb_gate_authority_name(hb_authority_t a)
{
    switch (a) {
    case HB_AUTH_SCOPE_TOKEN:      return "scope_token";
    case HB_AUTH_MANAGEMENT_TOKEN: return "management_token";
    case HB_AUTH_PASSIVE:          return "passive";
    case HB_AUTH_PRESENCE:         return "presence";
    case HB_AUTH_NONE:             return "none";
    default:                       return "unknown";
    }
}

static inline uint32_t hb_gate_effect_authorities(hb_effect_t e)
{
    switch (e) {
#define HB_EFFECT_AUTH_CASE(name, auth) case HB_EFFECT_##name: return (uint32_t)(auth);
        HB_EFFECT_AUTH_LIST(HB_EFFECT_AUTH_CASE)
#undef HB_EFFECT_AUTH_CASE
    default: return 0;
    }
}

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
    /* The authority offered is not one this effect accepts. Its own value because it is a different fact
     * from "no scope": the caller is not unauthorised, it is asking with the wrong kind of authority, and
     * a record that could not tell those apart would be the Q353 closed defect in a different place. */
    HB_GATE_REFUSED_AUTHORITY,
    /* The gate decided to allow and could not write the record that says so. Its own code
     * because "allowed" and "allowed but unrecorded" were the same value until now (Q155),
     * and for the effects whose record IS the engagement's product, the unrecorded one has
     * to be refused rather than announced. */
    HB_GATE_REFUSED_UNRECORDED,
    /* The 18 Dec audit, item 18: a null input and an effect id outside this build's enum are programming errors, and
     * they were answered with the permission decision - whose sentence sends the operator to a screen that cannot
     * help them. Appended, so no existing decision changes value. */
    HB_GATE_REFUSED_PROGRAM,
    /* A5: the effect acts on a host and the caller named none. Its own value because it is a different fact from
     * "no scope": a scope may be installed and valid, and the call is still unanswerable because there is no
     * target to judge it against. The probe's page says this in words rather than showing an empty list. */
    HB_GATE_REFUSED_NO_TARGET,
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
    /* Q353 closed: the authority the caller offers. HB_AUTH_NONE is what a caller that has not been taught about
     * authorities passes, and it is refused by every effect that declares one. */
    hb_authority_t authority;
    /* Q417: whether the caller named the network target the action acts on. Zero used to mean "this
     * effect has no target", which made the scope's CIDR check unreachable for every effect that
     * passes zero - which was all of them. */
    bool target_named;
    /* Q586 closed: presence, re-derived from live state by hb_gate_check_target(). A presence-proved effect used to be
     * asked with a scope token by the one runner every caller goes through, which refused it on a device with no
     * engagement and would have recorded an authority the effect does not take. The caller names what it can
     * offer; this is the fact the gate compares that name against. */
    bool presence;
} hb_gate_inputs_t;

_Static_assert(HB_EFFECT_AUTH_ROWS == (int)HB_EFFECT__COUNT,
               "every effect must declare the authorities it accepts in HB_EFFECT_AUTH_LIST");

// The claim row an effect answers to, or NULL when no row governs it. A row that
// does not exist is not a refusal: the register is allowed to have nothing to
// say about writing your own card.
/* Q417: the effects whose authority question is "is this inside the scope". The scope claims network
 * reach and nothing else, so an effect that cannot name a network target is not governed by it - and
 * saying that once, here, is what stops the other sites looking checked when they never could be.
 *
 * Two labels worth arguing about, because they are now the only thing deciding what a scope restricts:
 *
 * - SCOPED_APP is NOT network-bearing. It is a launch of an installed app by id (hb_app.c:87 calls
 *   hb_gate_check(HB_EFFECT_SCOPED_APP, ...) from hb_app_launch, which takes no address), so no launch
 *   can name a target and a CIDR cannot describe one. Classifying it network-bearing would refuse every
 *   launch with the no-target sentence, and the fix for that would be a target parameter on the launch:
 *   a feature added to make the label true, which is the wrong direction.
 * - WIFI_JOIN and WIFI_AP are NOT network-bearing for this rule's purpose: the target the scope
 *   compares is a network address, and what these name is an SSID or a BSSID, which a CIDR cannot
 *   describe. Classifying them network-bearing would refuse every join with the no-target sentence and
 *   the fix would be a fake address parameter - a feature added to make the label true, which is the
 *   direction this comment already warns about. Their bound is the capability bit and the scope token.
 * - CARD_WRITE is NOT network-bearing even though a remote client reaches it. What reaches it is the
 *   transfer page, guarded by the management token, and the card the write lands on has no address. The
 *   token is what guards it; the scope would have nothing to compare.
 *
 * As of this commit no network-bearing effect has a caller. The five classes that can name a target are
 * the ones the register refuses, and every live gated path (the console's writes, the Settings write,
 * the baseline set, the GPIO drive, the app launch, the inbox write) is local and passes target 0. So
 * the scope's network restriction governs nothing on main today.
 *
 * a closed finding: there was a refusal row for "names no target" and it was dead - the register refuses every
 * effect this helper names and the register is read first, so no call the product can make reached it.
 * The row is removed rather than kept as a guard, because a guard nobody can reach reads as though the
 * case were handled. What replaces it is a coupling: host/tests/test_gate.c asserts that every effect
 * named below is register-refused, so the day an allowed effect needs a target the build says so
 * instead of the dead row quietly becoming true. Do not make the gate look exercised by inventing a
 * caller for it. */
#define HB_EFFECT_TARGET_LIST(X)                                        \
    X(SCOPED_APP,    false)                                             \
    X(RADIO_TX,      true)                                              \
    X(CARD_WRITE,    false)                                             \
    X(IR_TX,         false)                                             \
    X(ERASE,         false)                                             \
    X(DEAUTH,        true)                                              \
    X(JAM,           true)                                              \
    X(CRED_CAPTURE,  true)                                              \
    X(FLOOD,         true)                                              \
    X(GPIO_DRIVE,    false)                                             \
    X(CONSOLE_WRITE, false)                                             \
    X(LOCK_SET,      false)                                             \
    X(BASELINE_SET,  false)                                             \
    X(RADIO_RX,      false)                                             \
    X(WIFI_JOIN,     false)                                             \
    X(WIFI_AP,       false)                                             \
    X(CARD_READ,     false)                                             \
    X(CARD_LIST,     false)                                             \
    X(NET_PROBE,     true)

/* Total on purpose: one row per effect, counted and asserted against the enum, so an effect added to the enum
 * without a decision here does not compile. The list is what the coupling in host/tests/test_gate.c reads, and a
 * hand-maintained list with a default would let an allowed effect that needs a target be added without anyone
 * deciding - the coupling would pass, the target check would be skipped, and nothing would say so. */
#define HB_EFFECT_TARGET_ROW(name, needs) +1
enum { HB_EFFECT_TARGET_ROWS = 0 HB_EFFECT_TARGET_LIST(HB_EFFECT_TARGET_ROW) };
#undef HB_EFFECT_TARGET_ROW
_Static_assert(HB_EFFECT_TARGET_ROWS == (int)HB_EFFECT__COUNT,
               "every effect must say whether it needs a network target: add a row to HB_EFFECT_TARGET_LIST");

static inline bool hb_gate_effect_needs_target(hb_effect_t e)
{
    switch (e) {
#define HB_EFFECT_TARGET_CASE(name, needs) case HB_EFFECT_##name: return (needs);
        HB_EFFECT_TARGET_LIST(HB_EFFECT_TARGET_CASE)
#undef HB_EFFECT_TARGET_CASE
    case HB_EFFECT__COUNT:   /* the sentinel, not an effect: there is nothing to classify */
        break;
    }
    return false;
}

static inline const char *hb_gate_effect_claim(hb_effect_t e)
{
    switch (e) {
    case HB_EFFECT_RADIO_TX:     return "C13";
    case HB_EFFECT_IR_TX:        return "C15";
    case HB_EFFECT_DEAUTH:       return "C17";
    case HB_EFFECT_JAM:          return "C18";
    case HB_EFFECT_CRED_CAPTURE: return "C19";
    case HB_EFFECT_FLOOD:        return "C22";
    case HB_EFFECT_WIFI_JOIN:    return "C36";
    case HB_EFFECT_WIFI_AP:      return "C37";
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
    // A console write carries no bit, and that is a decision rather than an omission (D-cons-presence, this
    // commit's row): the console is presence-only, the gate allows it on a proved presence before any
    // capability bit is read, so a bit here would be a permission the code never asks for. It used to say
    // HB_PERM_SYS_ADMIN, which nothing applied - the same defect as a comment claiming a caller the tree
    // does not have, one field over.
    // A PIN change is the person proving presence on the physical device, not a
    // privileged action on the world. It asks for a bit an operator can grant,
    // because requiring SYS_ADMIN here locked out the documented recovery path for
    // a forgotten PIN: nothing in the UI could grant that bit, so `lock clear`
    // was refused for the life of the device (Q04 closed).
    case HB_EFFECT_LOCK_SET:      return HB_PERM_HW_GPIO;
    /* Joining a network and running one are network configuration, not radio transmit: the device is
     * acting as a client or a host on a network that exists, not putting energy on a band. The operator
     * grants HB_PERM_NET_CONFIG once and both are available; without it the refusal names this bit. */
    case HB_EFFECT_WIFI_JOIN:     return HB_PERM_NET_CONFIG;
    case HB_EFFECT_WIFI_AP:       return HB_PERM_NET_CONFIG;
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
    case HB_EFFECT_RADIO_RX:      return "radio receive";
    case HB_EFFECT_WIFI_JOIN:     return "wifi join";
    case HB_EFFECT_WIFI_AP:       return "wifi access point";
    case HB_EFFECT_CARD_READ:     return "card read";
    case HB_EFFECT_CARD_LIST:     return "card listing";
    case HB_EFFECT_NET_PROBE:     return "network probe";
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
    case HB_EFFECT_RADIO_RX:      return "radio_rx";
    case HB_EFFECT_WIFI_JOIN:     return "wifi_join";
    case HB_EFFECT_WIFI_AP:       return "wifi_ap";
    case HB_EFFECT_CARD_READ:     return "card_read";
    case HB_EFFECT_CARD_LIST:     return "card_list";
    case HB_EFFECT_NET_PROBE:     return "net_probe";
    default:                    return "unknown";
    }
}

/* The same decision, short enough for a one-line footer on a 170 px panel. It lives here, beside the long name, for
 * the reason item 9b settled: a surface that keeps its own table of short names shadows the gate's, and drifts the
 * first time a decision is added - a screen saying something the gate stopped saying. One table, one place to add a
 * decision. Measured at 15 px of line: the longest of these is 19 characters, ~112 px, inside the 146 px box. */
static inline const char *hb_gate_decision_short(hb_gate_decision_t d)
{
    switch (d) {
    case HB_GATE_ALLOW:            return "allowed";
    case HB_GATE_REFUSED_REGISTER: return "not in the register";
    case HB_GATE_REFUSED_IMAGE:    return "image disowned";
    case HB_GATE_REFUSED_IMAGE_UNVERIFIED: return "image not verified";
    case HB_GATE_REFUSED_SCOPE:    return "no scope";
    case HB_GATE_REFUSED_TOKEN:    return "token refused";
    case HB_GATE_REFUSED_PERM:     return "no permission";
    case HB_GATE_REFUSED_AUTHORITY: return "wrong authority";
    case HB_GATE_REFUSED_UNRECORDED: return "not recorded";
    case HB_GATE_REFUSED_PROGRAM:   return "bad effect id";
    case HB_GATE_REFUSED_NO_TARGET: return "no target";
    default:                       return "refused";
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
    case HB_GATE_REFUSED_PERM:     return "refused: capability not granted - grant it in Settings > Permissions";
    case HB_GATE_REFUSED_AUTHORITY: return "refused: this effect does not accept that authority";
    case HB_GATE_REFUSED_UNRECORDED: return "refused: the authorisation could not be recorded";
    case HB_GATE_REFUSED_PROGRAM:  return "refused: this build has no such effect - a programming error, not a permission";
    case HB_GATE_REFUSED_NO_TARGET: return "refused: this action names a host and none was named";
    default:                       return "refused";
    }
}

// The decision, with no file system, no clock and no logging, so it can be
// tested against fixed vectors on the host. Order matters: the register is
// checked before anything else, because a class the product refuses is refused
// even on a fully authorised device. That ordering is what makes the refusal
// line a property of the build rather than of the operator's discipline.
/* Presence-only, named so it reads as a decision instead of a shortcut.
 *
 * A row of HB_AUTH_NONE declares that the effect's authority is not a token at all: the person holding
 * the device is the authority. The console is the effect this exists for, and the reason it is allowed
 * before the capability bits is the recovery path - a device that cannot be configured without first
 * being configured is a device that can be bricked by its own permissions.
 *
 * What it costs, stated plainly because a reader has to be able to weigh it: anyone holding the device
 * with a cable can install a scope token and open a scope, whatever the capability bits say. That is the
 * price of a device that can always be recovered. If a lock is ever meant to hold against the cable, this
 * is the decision that has to move first - the PIN would have to be read here, before the allow, and the
 * recovery story would have to be replaced rather than weakened.
 *
 * Two refusals, because they are two facts (method rule 9). The kind: a token offered to a presence
 * effect is the wrong authority, and refusing it here is what stops an engagement being recorded for a
 * PIN change. The state: the label is what the caller believes it can offer, so presence claimed with no
 * presence proved is refused rather than believed. */
static inline hb_gate_decision_t hb_gate_presence_only(const hb_gate_inputs_t *in)
{
    if (in->authority != HB_AUTH_NONE) return HB_GATE_REFUSED_AUTHORITY;
    if (!in->presence) return HB_GATE_REFUSED_AUTHORITY;
    return HB_GATE_ALLOW;
}

static inline hb_gate_decision_t hb_gate_eval(hb_effect_t e, const hb_gate_inputs_t *in)
{
    if (!in) return HB_GATE_REFUSED_PROGRAM;
    if ((unsigned)e >= (unsigned)HB_EFFECT__COUNT) return HB_GATE_REFUSED_PROGRAM;

    const char *cid = hb_gate_effect_claim(e);
    const hb_claim_t *cl = cid ? hb_claim_by_id(cid) : NULL;
    /* A row whose code is absent refuses exactly as a refused row does: a request that names an
     * effect this build does not contain must still get a decision, not a crash and not a silence. */
    if (cl && (cl->decision == HB_DEC_REFUSED || cl->decision == HB_DEC_ABSENT))
        return HB_GATE_REFUSED_REGISTER;


    // A manifest that is absent is a state the boot page states, and a board
    // flashed from source is entitled to it. A manifest that is present and
    // wrong is a device running an image its own record disowns, and that runs
    // nothing.
    /* A manifest this device cannot check is not a manifest it may trust: the
     * gated effects stay refused either way, and the boot page is where the
     * difference between "wrong" and "cannot check" is told to the person. */
    if (in->boot == HB_BOOT_REFUSED) return HB_GATE_REFUSED_IMAGE;
    /* Q732: a board with no manifest used to be allowed where a board that could not check its image was refused - the
     * unknown sorted as safer than the known, which is the inversion this gate exists to prevent. A board that carries no
     * manifest cannot prove what it runs either, and it is refused on the same line. A development board that needs gated
     * effects gets a provisioned manifest; it does not get a hole. */
    if (in->boot == HB_BOOT_ABSENT) return HB_GATE_REFUSED_IMAGE_UNVERIFIED;
    if (in->boot == HB_BOOT_UNVERIFIABLE) return HB_GATE_REFUSED_IMAGE_UNVERIFIED;

    /* Q353 closed: the authority the caller offers has to be one this effect accepts, and the accepted set is
     * data (HB_EFFECT_AUTH_LIST) rather than a branch here. Checked after the register, so a class the
     * product refuses is still refused whatever the authority, and before the scope, because "you asked
     * with the wrong kind of authority" is a different fact from "you have no scope" and a record that
     * could not tell them apart would be the same defect one field over. A row of HB_AUTH_NONE declares
     * that the effect's authority is not a token at all, so nothing is refused on its account here. */
    {
        const uint32_t accepted = hb_gate_effect_authorities(e);
        if (accepted == 0) return hb_gate_presence_only(in);
        if ((accepted & (uint32_t)in->authority) == 0) return HB_GATE_REFUSED_AUTHORITY;
        /* Q591 closed: a presence claim is checked against the lock rather than believed from the caller (method
         * rule 9) - a claim with nothing proved is refused by the same rule that refuses a token of the wrong
         * kind. The allow is not returned here: presence carries no scope and no token, but it is not a skeleton
         * key either, so the capability bits below are still applied to it. */
        if (in->authority == HB_AUTH_PRESENCE && !in->presence) return HB_GATE_REFUSED_AUTHORITY;
    }

    /* A5: an effect that acts on a host and was given no host is refused here, before any authority is weighed.
     * The target is not a convenience: a probe with none has nothing to judge against a scope, and answering it
     * with the scope's refusal would put "no scope" in the record about a device whose scope is fine. */
    if (hb_gate_effect_needs_target(e) && !in->target_named) return HB_GATE_REFUSED_NO_TARGET;

    /* Q353 closed: the management token is the operator's own credential, presented to the device and checked
     * where it is presented (the web handler compares it in constant time against the value the device
     * shows on its own screen). It is not an engagement, so the three checks below - a scope, a token
     * window, and the capability bits a token's holder may use - do not describe it and are not applied
     * to it. The register and the boot state are applied above and still are: a device whose image it
     * disowns does not take a card write either. This is why the card write declares both authorities:
     * it is the one action that has to work before any scope token exists, because the inbox is where a
     * signed token arrives. The record names the authority, so a card write approved this way cannot be
     * read later as one an engagement approved. */
    if (in->authority == HB_AUTH_MANAGEMENT_TOKEN) return HB_GATE_ALLOW;

    /* Q447: passive use is allowed on a device with no scope, and that is the whole of its authorisation:
     * the class says nothing was presented because nothing is acted on. It sits here, after the register,
     * the boot state and the target check, so a refused class or an image the manifest disowns still
     * refuses it, and the table above has already refused this class on every effect that does not declare
     * it. One place decides: the five apps that take a radio ask the gate at acquisition and are told this
     * answer, rather than one interface file deciding for them. */
    if (in->authority == HB_AUTH_PASSIVE) return HB_GATE_ALLOW;

    /* Q591 closed: the person at the device is the owner saying yes, so a presence effect needs no scope and no
     * token. It is placed after the register, the image, the target check and the authority row, and before the
     * capability bits, which it does not bypass - a card write still needs the NFC bit. */
    if (in->authority == HB_AUTH_PRESENCE) {
        const uint32_t need = hb_gate_effect_perm(e);
        if (need && (in->perms & need) != need) return HB_GATE_REFUSED_PERM;
        return HB_GATE_ALLOW;
    }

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
/* Q185 closed: the authorisation record's worst case was a sentence in a comment - "about 370 of these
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
    /* Q353 closed: which authority the caller offered. Machine key, not a display string. */
    const char *authority;
    const char *target, *token, *operator_name, *scope, *case_id, *mode, *clock;
    long time_unix;
    unsigned long long monotonic_ms;
    unsigned long boot_id;
} hb_gate_record_fields_t;

/* Q449/queue item 3: what the mapping is handed, so the mapping itself is compiled and tested on the host. The device
 * fills it from the scope, the lock and the clock; a suite fills it with what it is testing. */
typedef struct {
    bool lock_set;
    int32_t free_kb;
    const char *token, *operator_name, *scope, *case_id;
    const char *mode, *clock;
    long time_unix;
    unsigned long long monotonic_ms;
    unsigned long boot_id;
} hb_gate_env_t;

/* The fields a decision produces, from the decision and the environment rather than from device reads, so the code
 * that decides what the record SAYS is compiled by the host build. The sink stays device-only: this is what the record
 * would say, and a green suite over it is not evidence about bytes on a card. */
hb_gate_record_fields_t hb_gate_record_fields_from(hb_effect_t e, hb_gate_decision_t d, const char *target,
                                                   hb_boot_state_t boot, hb_authority_t authority,
                                                   const hb_gate_env_t *env);

/* Returns the bytes written, or 0 when the record does not fit cap. */
size_t hb_gate_record_build(char *out, size_t cap, const hb_gate_record_fields_t *f);

/* Q223: the free-space measurement on its own, so the "could not measure" branch is reachable from a
 * host test. Returning HB_OK from the stub in every suite made -1 unreachable and free_kb a constant. */
int32_t hb_gate_free_kb(void);

hb_gate_decision_t hb_gate_check_target(hb_effect_t e, uint32_t target_ip_be,
                                        hb_authority_t authority);
hb_gate_decision_t hb_gate_check(hb_effect_t e, hb_authority_t authority);
uint32_t hb_gate_refusals(void);
