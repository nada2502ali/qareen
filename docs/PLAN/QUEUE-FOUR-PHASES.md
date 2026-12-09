# Four phases: what each one closes, and what proves it landed

**Which question this answers:** none now. This is the record of the ordering that was replaced; the live ordering is `docs/PLAN/QUEUE.md`.

Written 2026-12-07 at the request of the person this firmware is for: everything
open tonight, in four phases, with a report at the end of each phase and
implementation ideas for the next one at every phase end.

The rule that governs every phase below, in his words: we are not adding a lot of
new features. We improve the existing features first, then add a good feature that
serves an old one, or a new feature but only one or two at most. We do not want the
user getting lost in the tool. Every phase is answerable against that rule in the
table at the bottom.

Two sequencing rules of our own:

- A phase ends in a state that can be looked at on a device. A half-applied tree is
  worse than a smaller phase.
- Security work is not parked at the end because it is uncomfortable, and it is not
  run after the code it protects. The provisioning boundary lands before the card,
  because the card's key lives inside it.

`docs/PHASES.md` stays the record of what is real (written, compile-verified, run on
glass). This file is the order of work, not a status claim.

## Phase 1: finish the screen pass

**What closes.** The layout fix pass that is in flight: every app view onto the
region pattern, the Terminal's page-level question, the BLE caveat's width on a
320 px board, and the audit handover file (`docs/AUDIT/handover.md`).

**What the user sees differently.** Every app page ends on a whole row or a whole
line on all four boards. No label is sliced through its glyphs at the edge of a
scroll region. Every button is reachable instead of hanging past the frame. The
Terminal behaves like the app pages do, because it is sized by the same rule.

**Improves.** The fifteen existing screens. Nothing new is added.

**Adds.** Nothing.

**The check that proves it.** `make sweep` (128 frames) at 0 failed with no
exclusion list; a per-frame check that no text box is clipped and that a scrolling
body ends on an item boundary, run on t-deck, cardputer, t-watch-s3 and t-embed;
`make layout`, `make tests`, `make docs-check` green; and the handover file
existing with tree state, a file inventory with a one-line purpose each, the sensor
and peripheral list read from the code, the board list with screen and input
differences, and the fragile places named.

**Closed inside this phase already.** The infrared page on t-watch-s3, which cut its
first row: 57 px of content, 30 px of chrome, a 24 px row and 3 px of slack. Fixed by
one rule in `hb_app_body_for()` (a body takes one row when a whole line does not fit)
rather than by shaving the panel's padding, with the four candidate shapes compared
in D96.

**Added to this phase on the owner's instruction at 19:51: the input drivers and the
button map.** Of the four frame boards only t-deck (trackball) and t-embed (encoder)
respond at all today, and the UI reads no keyboard on either board that has one, so
the 135 px frames are a display check and not evidence of a usable screen. A board a
person cannot operate is a broken board, which is a defect fix under this phase's
"adds nothing" promise. D98 is the map: rotate/press/long-press on the encoder
boards, trackball plus arrows/Enter/Esc on t-deck, arrows/Enter/Esc on cardputer. The
check is a per-board input test in the harness plus a keymap table the firmware reads
instead of a switch scattered across screens.

**Implementation ideas for phase 2.** The auditor starts from the handover, so the
handover names the fragile places with file and line, and says which check would
have caught each. The GUI reference's patterns become checks in
`host/render/check_layout.py`, so an audit finding can be re-run rather than
re-read.

## Phase 2: the audit, and the GUI reference

**What closes.** The full code audit (todo-01M98SMTJBN96D582F7135J9WS), wide and
narrow scope, run by an agent that did not write the code, starting from the
handover; and the GUI/UX reference (todo-01M98SMMMSZ4THPKVD2TCRQHTX): ten patterns
to copy and seven not to copy, per screen, each with a mechanical check.

**What the user sees differently.** Nothing on the screen. What changes is what we
know: a defect list with file and line, and a rule sheet per screen that later work
is measured against.

**Improves.** The trustworthiness of everything already written. No screen changes.

**Adds.** Nothing.

**The check that proves it.** Each of the ten patterns has a check implemented in
the harness, and it fails on any screen that violates it; each of the seven
anti-patterns has a check that fails on a screen that adopts it; the audit report
exists with every finding triaged fix-now / later / will-not-fix with the reason,
and the fix-now set is closed before the phase ends.

**Implementation ideas for phase 3.** The audit's two known gaps (no token signer
in the tree, no revocation path) become phase 3's first items, because a security
phase that leaves them is a security phase that did not happen. The GUI checks
become the acceptance test for the card's own screens, so the card cannot arrive
with a screen that breaks a rule the rest of the UI follows.

## Phase 3: security and the provisioning boundary

**What closes.** The encryption and security study's work items
(todo-01M98SWGRKSYRTMCV6D7QE9N9G) as far as they can land without hardware: the
twelve hardening items, the one-way provisioning boundary, the boot screen's state
line, and the honest statement of what card encryption protects.

**What the user sees differently.** Before anything is flashed, the boot screen
states the board id, the firmware version, the build hash and the secure-boot
state, so an unprovisioned unit cannot be mistaken for a provisioned one. A device
that has not been through the ceremony says so by name instead of pretending, and a
card initialisation on it is refused by name.

**Improves.** The boot screen and the claims register, both of which already exist.

**Adds.** One thing: the provisioning state and its ceremony as a build step with
tests.

**The check that proves it.** A test that a provisioned image's build refuses the
plaintext UART flash path; boot-screen frames on all four boards showing the four
facts; unit tests for the provisioning state machine; and DECISIONS carrying the
one-way boundary, the DS facts and the scheduling constraint.

**Facts this phase must honour, read from primary sources rather than recalled.**

- Release-mode flash encryption write-protects `SPI_BOOT_CRYPT_CNT` and sets
  `DIS_DOWNLOAD_MANUAL_ENCRYPT` (IDF v5.5, flash encryption page), and eFuse bits
  cannot be cleared: a device that has been through the ceremony can never take a
  plaintext UART flash again. Development units therefore stay unencrypted with no
  secure-boot digest, and the ceremony is a build step with tests.
- The DS peripheral on this part is RSA-only (TRM v1.8 chapter 22, no ECDSA
  anywhere). Nothing in the design may assume DS signs ECDSA.
- While DS is signing it holds the RSA accelerator and calls the AES accelerator,
  which cannot be used while DS works: a boot-chain signature and a card file write
  cannot overlap. That is a scheduling constraint, not a bug to find later.
- `CONFIG_MBEDTLS_GCM_C` is default y and our `sdkconfig.defaults` sets no mbedTLS
  options, so GCM is available. XChaCha does not exist in this IDF fork.

**Implementation ideas for phase 4.** The card's root key is the eFuse HMAC key
burned at provisioning, so no card code owns a key. The "refuse by name" pattern
built here for an unprovisioned device is the same pattern card initialisation
uses, which means one state machine and one set of strings.

## Phase 4: the card, and the Terminal's keyboard

**What closes.** The SD card and terminal feature
(todo-01M98ST2ETYK3NB2CVAM133YXS).

**What the user sees differently.** On a board with a keyboard, the Terminal takes
typing. A card on first insert is read, what it holds is shown, and it is erased
only after a yes. After initialisation the device recognises its own card and does
not ask again. Data on a card that is removed is sealed. The tool library appears,
filtered by the refusal list, with a refused entry recorded as refused and the
reason kept.

**Improves.** The Terminal, which today ignores a keyboard on a keyboard board, and
the tool library surface that already exists in the app set.

**Adds.** One feature: the card. Nothing else.

**The check that proves it.** Keyboard input tests per board (matrix on cardputer,
I2C on t-deck); a format test that a card holding foreign files is never erased
without confirmation; a second-insert test that no prompt appears; a removal test
that a sealed file cannot be read without the device; a library test that every
refused entry is recorded refused with its reason; and a check that no screen
claims more protection than the key's location allows.

**Open questions, to close in DECISIONS before any code.** Key storage on a part
with no secure element (the HMAC eFuse is the answer; the failure modes of a lost
device have to be written beside it); what happens when the card fills mid-write;
how the library is signed and updated; and whether the sealed form is our own
container or a filesystem-level scheme. The honest limit goes in DECISIONS and in
the UI text: this protects the card if it is lost or stolen, not the device, and
anyone holding the device who can read its flash can reach the key.

## The rule, phase by phase

| Phase | Improves | Adds | Answerable to "do not add many features"? |
| --- | --- | --- | --- |
| 1 | fifteen existing screens | nothing | yes: it adds nothing |
| 2 | the trust in what exists | nothing | yes: it is review, not product |
| 3 | the boot screen, the claims register | the provisioning state | yes: one thing, and it protects what exists |
| 4 | the Terminal, the library surface | the card | yes: one feature, and it serves the Terminal |

## How a fix is chosen

Standing rule from the owner, 19:52, and it applies to every defect from here.

Before a defect is fixed, write the candidates: two at minimum, three when the
defect touches more than one screen or more than one board. Compare them on the
same criteria every time, so the comparison is reviewable rather than a paragraph of
taste:

1. correct on all four boards;
2. maintenance cost;
3. whether it makes the next defect easier or harder;
4. whether it can be undone.

Then record the choice in `docs/DECISIONS.md` with the alternatives and the reason
each lost. The losing options stay in the record even when they lost badly: "we
tried that and here is the number" is what stopped three reverts in one night. A
defect with one obvious correct fix gets one line saying so and moves; this is not a
licence to write an essay about a typo.

D96, D97 and D98 are the first three entries written under the rule.

## What a phase report says

1. What closed, named by the thing that was open.
2. What he will see differently when he looks at the device.
3. The check that proves it landed, with its numbers.
4. What is still open, with the measurement, not an adjective.
5. The implementation ideas for the phase after it.
