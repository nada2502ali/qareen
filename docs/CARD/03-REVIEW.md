# The card - critical review of the plan

Read `02-PLAN.md` against the tree before writing any of it. Seven things were wrong or missing. Each is a change
to the plan, and the first one changes the design.

**R1. A card is one file away from looking like a stranger's card.** The plan decided the state from the marker
alone. The marker is plaintext, so anyone can delete it - and the device would then treat a Qareen card as a
stranger's card, offer to erase it, and an operator's yes would destroy a card the device had made. The marker
cannot be made undeletable, so the state has to be read from more than the marker: `hb_card_inspect` also looks at
whether `DATA/` holds sealed containers. Marker absent with sealed data present is its own state,
`HB_CARD_MARKER_MISSING`, and its summary says the card looks like one this device made whose marker is gone. The
erase still needs a yes; what changes is that the device no longer pretends it found a stranger's card.

**R2. "Sealed to another device" and "someone edited the marker" are the same observation.** AES-GCM's tag fails
both ways, and nothing in the container distinguishes them, so a state named for one of them would be a sentence
the device cannot support. The state is `HB_CARD_SEALED_ELSEWHERE` and the sentence gives both possibilities
without claiming which: the seal does not open under this device's key, so either another device made this card or
the marker was changed after it was written. That also decides the test: the suite simulates the state by flipping
a byte in the sealed line, because that is the same thing the device sees.

**R3. The erase has no authority it can ever satisfy, and that is a real gap.** `HB_EFFECT_ERASE` accepts
`HB_AUTH_SCOPE_TOKEN` and nothing else, and nothing in the tree calls it: the effect is proved by tests and by
CBMC and has no caller. A scope token names a network target and an engagement, and the person holding a card at
the first-insert screen has neither. So requirement 4's "erased only behind a yes" cannot be reached on a device
with no engagement. The plan's step 5 keeps the gate call, because a refusal that is true is better than a second
path that decides for itself - `card erase` will be refused with the gate's own sentence - and the gap goes to the
parent as a decision, not as an edit to the effect table. Changing ERASE's authority would move a row that CBMC,
`test_gate.c` and `test_token.c` all read, and a change like that made to make one feature work is how a gate
starts bending.

**R4. The budget check walks the half on every write.** There is no cached figure that stays true when a laptop
writes to the card with the device off, so the check reads the directory. The plan now says so, and the walk is
the same bounded walk the first-insert summary uses, with the same cap: a half holding more entries than the cap
is refused a write rather than measured optimistically. That is the safe direction and it is stated.

**R5. The marker's plaintext half is covered by the seal.** The seal is over a canonical string carrying every
field in the file, not only the id, so editing the budgets is a refusal and not a silent change. Without that the
sealed line would protect one number and leave the two that decide whether a write is allowed.

**R6. The marker is text on purpose.** It is hex rather than a binary container so a person can read the card id
with a text editor on a laptop, which is the same reason the library half is plaintext. The cost is that the
sealed line is about 150 characters; the alternative is a file nobody can inspect.

**R7. The library half is a reservation and an index today, not an install path.** Requirement 3 is about the
card's shape - half for the library - and requirement 6 is about the filter. D133's signed install path needs a key
the device already trusts, and provisioning is parked, so the index is what this step can honestly write: the tools
this board can run, and the count of what the board hid. The plan's step 6 says that instead of implying a library
installer.

Two smaller ones: the plan's step 1 asked for a suite before the module existed, which is not a red direction, it
is a compile error - the red direction is the version that always answers FIRST; and `card init` has to write the
marker, read it back and re-decide before it reports success, or it is the shape Q373 closed: a write with no read-back proves nothing, and here it would prove it about a card.
