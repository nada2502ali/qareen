#pragma once
/* C01: trust on first use, with the chain as the authority.
 *
 * The store holds one signing key. The chain record for it is written before the key is
 * accepted, so the chain - not an NVS flag - is what says this device was provisioned. A flag
 * is the thing a wipe takes with it, and then the device decides it was never provisioned and
 * learns a new root from whoever asks first.
 *
 * This header and the decision function are the shape the rest is built on. The state table is
 * pure: it takes what the store says, what the card says and what the chain says, and returns
 * one state. It is decided at boot and never re-decided by an install path.
 */
#include "hb_types.h"

#define HB_TRUST_FP_HEX 64   /* SHA-256, hex */

typedef enum {
    /* Nothing in the store, nothing in the chain: this device has never verified a token. The
     * offer path is allowed, once, and only with an explicit confirmation from a person. */
    HB_TRUST_UNPROVISIONED = 0,
    /* A key in the store, and the chain records the same fingerprint. */
    HB_TRUST_TRUSTED,
    /* The chain records a trusted key; the store does not have it. That is loss, not first use. */
    HB_TRUST_LOST,
    /* The store has a key the chain does not record, or the chain has a record the store cannot
     * match, or the store will not parse. Refused, and never re-learned. */
    HB_TRUST_CORRUPT,
    /* The card the evidence is written to cannot be read, so the store cannot be checked against
     * the chain. Installs are refused; a device whose evidence store is unreadable does not get to
     * decide it was never provisioned. */
    HB_TRUST_NO_CARD,
} hb_trust_state_t;

typedef struct {
    bool store_has_key;   /* the NVS store holds a key that parsed */
    bool store_parsed;    /* false when the store held something that would not parse */
    bool card_readable;   /* the case directory could be opened */
    bool chain_has_any;   /* a trust-key-*.txt record exists in the chain */
    bool chain_has_this;  /* ... and its fingerprint is the one in the store */
} hb_trust_facts_t;

/* The state table is pure and private: it is reached through hb_trust_init(), and what a caller
 * asks is hb_trust_state(). */

const char *hb_trust_state_name(hb_trust_state_t s);

/* The sentences the screen shows. They live here, next to the state that produces them, so the
 * suite asserts the string a person reads and not a paraphrase of it. Each one names where the
 * fix lives (Q406). */
const char *hb_trust_refusal(hb_trust_state_t s);   /* NULL when the state allows an install */
const char *hb_trust_first_use_sentence(void);      /* shown with the fingerprint, before confirming */

/* ---- the store, the chain scan, and the two paths that change what this device trusts ---- */
hb_result_t hb_trust_init(void);
hb_trust_state_t hb_trust_state(void);
const char *hb_trust_pem(void);
uint32_t hb_trust_key_id(void);
const char *hb_trust_fingerprint(void);
const char *hb_trust_last_refusal(void);
/* SHA-256 of a PEM exactly as the file holds it, lower-case hex, HB_TRUST_FP_HEX characters and a
 * NUL. The first-use screen calls this on the key it has just read, before anything is stored, so
 * the operator can hold the fingerprint on the screen against the one the signer printed. It says
 * nothing about whether that key is the right one: only the person comparing can say that. */
hb_result_t hb_trust_fingerprint_of(const char *pem, char out[HB_TRUST_FP_HEX + 1]);

hb_result_t hb_trust_offer(uint32_t key_id, const char *pem, bool confirmed);
hb_result_t hb_trust_replace(uint32_t key_id, const char *pem, const char *reason);
