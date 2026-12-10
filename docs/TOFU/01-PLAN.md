# Q590 and Q591 closed - the two halves of the card copy

The parent's reading: the two devices are different devices, and the honesty is in saying which is which rather than
in a press that proves nothing.

## Q590 - a first-use device says so

**The line**, written here first and rendered from here, not invented by the screen:

    NO OWNER YET
    This device was provisioned on first use, 10 Dec 2026.
    Key 7A3F-21C9.
  This key was trusted because it came on the card you inserted.
  If that card is not yours, wipe this device and set it up again.

- Eight hex, grouped four and four: the fingerprint's job is to be read out loud and compared with a card, and 64 hex
  is not.
- The date and the key come from the record `hb_trust_offer` already writes before it accepts, so the line reports
  evidence the device holds rather than a second copy of it.
- It sits until a PIN is set, which is the moment an owner exists.
- Copy rules: no source identifiers, the device's palette, the refusal vocabulary the open copy row owns. The
  sentence is the register's sentence; the screen renders it and does not paraphrase it.

**Where it renders**: the mission app's first-use panel, under the fingerprint it already shows, in the unprovisioned
state the TOFU work made reachable. A frame in that state proves it draws, so this needs no new harness state.

**Also owed, and not a screen**: the same sentence in the register (it is Q590's row) and "provision the device before
it leaves your hands" in the flashing guide.

**Not building**: the confirmation code. It proves the holder read the screen on the device the holder is holding.

## Q591 closed - a provisioned device's card press asks for something

**The gap**: with a trusted key, the card copy accepts a token the key signed and the press asks for nothing, while the
web path asks for the management token. One factor where the device has a PIN and an owner who could consent.

**The shape**: `HB_AUTH_PRESENCE` as a fourth authority bit, because `HB_AUTH_NONE` is 0 and a mask cannot express
"presence or the management token". The authority stage refuses a presence claim with no presence proved - the same
rule as everywhere else: the caller's label is checked against the lock, not believed. `CARD_WRITE`'s row takes it.

**The asymmetry, stated on purpose**: the card press offers `HB_AUTH_PRESENCE` when a trusted key exists and stays
open when there is none, because a fresh device has no owner to ask. The web inbox stays the route for an operator who
is not at the device, and it already carries the management token.

**Plants**, one each: a provisioned device with no presence refuses the press and does not trust the key; the same
press with presence proved goes through. Both measured red against the pre-fix path first.

**The refusal the screen shows**: the same words the rest of the device refuses in, naming what is missing - not a
generic "failed". A refusal nobody can read is one people work around.
