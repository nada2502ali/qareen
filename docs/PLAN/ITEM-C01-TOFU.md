# C01/C03: trust on first use, designed before it is written

The owner chose trust on first use. This is the shape, written before the code, because
TOFU done carelessly is worse than no verification: a device that learns a key from
whoever presents one first, silently, is a device that says "verified" about a key
nobody checked.

## What is true today

`hb_crypto_keys()` returns 0 in the device build (`hb_crypto.c:39-52`): the shipped
firmware carries no key, on purpose, so an unprovisioned device refuses every manifest
and every evidence head instead of trusting a key from the tree. `hb_scope_install_token_file()`
(`hb_scope.c:124`) reads a token from the card and hands it to `hb_scope_install_token()`,
which needs a key by id and finds none, so it refuses. `app_mission.c:96-109` calls the
install ungated, which is right for a bootstrap and dies at the same place.

So the product today has a verification path with no key to verify with, and an install
button that cannot succeed. C03 is the same fact seen from the other end.

## The trust store

One module, `hb_trust.c` / `hb_trust.h`, and no other code decides what this device
trusts.

    typedef enum {
        HB_TRUST_UNPROVISIONED,   /* nothing recorded, nothing in the chain: first use */
        HB_TRUST_TRUSTED,         /* a key, and the chain agrees it was recorded */
        HB_TRUST_LOST,            /* the chain says a key was trusted; the store has none */
        HB_TRUST_CORRUPT,         /* the store and the chain disagree, or the store will not parse */
    } hb_trust_state_t;

Stored in NVS, namespace `trust`, schema version 1: `key_id` (u32), `key_pem` (the
subject public key info), `fp` (hex SHA-256 over the DER of that SPKI), `installed_ms`
(0 when the clock was not set, because a time nobody can prove is not a timestamp).

The state is decided at boot, once, and never re-decided by the install path:

| NVS | chain says a key was trusted | state |
|---|---|---|
| absent | no | UNPROVISIONED |
| absent | yes | LOST - refused, never re-learned |
| present, parses, `fp` matches the chain record | yes | TRUSTED |
| present, but will not parse or disagrees with the chain | either | CORRUPT - refused, never re-learned |

Absent plus a chain record is loss, not first use. That distinction is the whole point
of writing the record before the key is accepted: it is what makes "somebody wiped my
device" visible instead of giving the next token a clean slate.

`hb_crypto_keys()` stops returning 0 and returns the trusted key from this store, in the
same shape it returns on the host. Everything downstream - the manifest check, the
evidence head check, the token check - keeps working unchanged, which is why the store
is the right place to fix this and the verifiers are not touched.

## First install

1. The token is parsed with no key check, and its `key_id` is read.
2. If the state is UNPROVISIONED, the screen says, in these words, with the fingerprint
   under them:

       This device has never verified a token.
       It will trust this key from now on:
       <fingerprint, 4 groups of 8 hex>
       Compare it with the fingerprint your signer prints.

   and requires an explicit confirmation. No confirmation, no install. This sentence is
   a claim about device state, so it gets a frame, and it is the frame that decides
   whether the product's central claim is true or a lie with a warning on it.
3. On confirmation, the key is written to the evidence chain **before** it is accepted:
   `hb_evidence_write("trust-key-<fp>.txt", ...)` carrying the fingerprint, the key id,
   the words "trust on first use", and whether the clock was set. If that write fails,
   the install does not happen and the screen says the record could not be written. This
   is Q369 closed's rule at the bootstrap: an unreadable or unwritable store means refuse, never
   re-learn.
4. Only then is the key stored in NVS, and read back and compared. A read-back mismatch
   is CORRUPT, and the token is refused.
5. The token is verified and installed by the existing path.

If the state is anything other than UNPROVISIONED, the first-install screen never
appears. A later install must match `key_id` and `fp`; a mismatch is refused with both
fingerprints on the screen, not in the log (Q406: the refusal names where the fix lives).

## Replacing a trusted key

Separate action, never a side effect of installing a token signed by a different key:
`hb_trust_replace()`, reachable from the console (`trust replace <path>`) behind the
console PIN, and from Settings behind the same confirmation. It requires (a) the console
unlocked or the on-screen confirmation, (b) a chain record naming both fingerprints and
the reason, written before the swap, (c) a read-back check. Cost: one function, one
console command, one Settings row with a confirm, three frames (offer, mismatch,
replace). Small in code, and it is the only path by which the root of trust changes, so
it stays its own action.

## C03: the arm step

`hb_app_arm()` exists, is called by nothing, and `hb_app_launch()` does not require it,
so a gated app launches on one tap with no confirmation step - the step the product
promises in its own words. The fix is to give it a caller, not to delete it: the Recon
page gets an ARM control that calls `hb_app_arm("recon")`, the launch path requires
armed for an app whose claim is gated, and disarming happens on launch, on END, and on
the scope ending. Deleting it instead would remove the confirmation step from the
product's story, which is the opposite of what the token work is for.

## What the first use needs that this plan did not say

A token carries a `key_id`, not a public key (`hb_token.c:79` reads the id at byte 124, and the
signature is checked against the key that id names). So "the device learns the signing key from
the first token it is offered" is not implementable as written: there is nothing in the token to
learn. The public key has to arrive as a file, and the tree already has the surface for it - the
transfer page puts a file in `inbox/`, which is where the token comes from.

The first-use flow is therefore: `inbox/token.qrt` and `inbox/trust.pem` both present, the key id
in the token must match the id the PEM carries, the screen shows the fingerprint of that PEM and
the sentence, and the confirmation hands both to `hb_trust_offer()`. If the PEM is absent the
refusal says the device needs the signing key file beside the token, in the same words the
no-card refusal names the card. A later install needs only the token: the key is in the store by
then and a mismatch is refused with both fingerprints.

This is written down before the screen is built because the screen's first sentence was about to
describe a flow the token format does not support.

## Decisions taken after the first read

- **Replacement is in the same pass**, not later. A trust store with no replacement path is a
  device that becomes a brick the first time the signing key rotates, and rotation is certain.
  It is also the only way a key may change: a token signed by a different key can never install
  itself as the new root, and the replacement record carries the old fingerprint and the new one.
- **The first-install frame is rendered alone**, looked at, and sent on its own. It is not
  batched with the mismatch and replace frames, because it is the screen where the product's
  claim either becomes true or becomes a lie with a warning printed on it.

## The one question the code has to answer first

How the store learns that the chain already holds a key, when the store itself is the thing
that is missing. The chain record is the authority, so the check has to read the card, not NVS:
the case directory is scanned for `trust-key-*.txt` at boot. If there is no card, the store
cannot be checked against the chain, so installs are refused with that reason on the screen -
a device whose evidence store is unreadable does not get to decide that it has never been
provisioned. That is Q369 closed's rule again, and it is the first thing the suite will pin down.

## The risk this design accepts, written down

Trust on first use means the first token presented to a fresh device becomes the root of
trust. On a device an attacker can reach before the operator's first legitimate install,
that attacker can be the root. The mitigations are the ones above and no more: the
fingerprint is shown and compared by a person, the record is written before the key is
accepted so the event is visible afterwards, and a later change of key cannot happen
silently. A device that has never been provisioned is the one moment where a wrong first
answer is cheap to make, and the confirmation screen is the only thing standing there.

## Tests that name what they prove

`host/tests/test_trust.c`:

- a fresh device with an empty chain is UNPROVISIONED and the offer screen is required
- accepting writes the chain record before the key, and a failing chain write refuses
  the install (the store is untouched, and a second attempt still asks for first use)
- an accepted key is TRUSTED, and a second install of the same key does not re-record
- a different key on a provisioned device is refused, and the store is unchanged
- an empty store with a chain record is LOST, and an offer is refused
- a store that will not parse is CORRUPT, and an offer is refused
- a read-back mismatch is CORRUPT
- replace requires its record and changes the fingerprint the verifiers see

The three screens carry `caps:` markers for the claim they back, and their frames are
rendered from harness fixtures with the commit hash in the filename, like every other
frame in this tree.

## Order

1. `hb_trust.c` with the state machine and `hb_crypto_keys()` reading it, plus the suite.
2. The first-use confirm and the two refusals as screens, with frames.
3. C03's arm control.
4. The `nvs_keys` partition change, applied from the branch that already exists, with the
   migration note: the erase cost is zero today because no unit is in the field, and it
   will not be zero later, which is why it lands now.
