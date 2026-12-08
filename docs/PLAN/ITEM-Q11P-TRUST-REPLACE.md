# ITEM 11p: three sentences promise a path that does not exist

## What the code says
`hb_trust_replace()` is the only way back from a lost key, and the only way to rotate one. It has no
caller outside `hb_trust.c`.

Three sentences a person reads point at it, in `hb_trust.c`:

- line 53, the lost refusal: "...not a new device. Replace the trusted key from Settings or the console."
- line 56: "trusted key from Settings or the console; this device will not learn a new key..."
- line 212, the store-corrupt refusal: "replace the trusted key from Settings or the console."

Neither surface can do it. `hb_console.c` has no trust command, and the settings app has no trust
action. So the refusal tells an operator where to go and both places are walls. That is the same defect
class as the no-card wording: a refusal that sends someone looking for something they cannot find is a
refusal they will ignore.

## Why this is not "add a caller"
A replacement needs three things the product has not decided:

1. **Where the new key comes from.** The card is the only thing the device can read without a network.
   The chain already stores records under `cases/<case>/captures/`, and a replacement key dropped there
   as `trust-key-<fp>.txt` would be the same shape the scan already reads. A console paste of a PEM is
   the other option, and it puts a private-ish blob into a line-buffered console.
2. **Who confirms it.** Replacing the trusted key is the action that decides whose signatures count.
   It cannot happen on one keystroke, and the confirmation has to say the fingerprint being replaced
   and the fingerprint being installed, because that is the comparison the operator is making.
3. **What the record says afterwards.** `record()` already writes old fingerprint, new fingerprint, key
   id and reason. The reason has to come from the operator, not from the code, or the chain fills with
   "replaced" and no account of why.

## Options
- **A. Console command** `trust replace <key-id> <reason>` that reads the offered PEM from a fixed card
  path and asks for a `yes` that names both fingerprints. Cheapest to wire, testable in the suite, and
  it matches the sentence that says "the console".
- **B. Settings action** on the record page: pick the offered key from the card, show both fingerprints,
  confirm. More work, and the settings page has no file picker today.

A is the smaller honest step, and the sentence can keep saying "the console" while the Settings half is
either wired later or removed from the sentence. Leaving the sentence promising both while neither
exists is the one option that is not open.

## What this needs from the parent
The key source decision (card file vs console paste) and whether the console command is acceptable as
the only path for now, with the Settings half of the sentence dropped until a settings action exists.
