# Reviewer item 1: C12, C14, C15 built, and the touch block

Study first, then a plan, then a critical read of the plan, then the work. This file is the first two
steps and the question the plan cannot answer from the tree.

## What the register says today

`components/qareen/src/core/hb_claims.h`:

- **C12 SUB-GHZ RX** - `HB_DEC_STUB`. "a CC1101 on the SPI bus: hb_hal_board probes the chip's VERSION
  register and reports the module when it answers ... There is no receive path in this build". Its note:
  "the app draws module status and nothing else. No frame path is written, so the claim is the absence of a
  receiver, not a receive."
- **C14 NFC READ UID** - `HB_DEC_STUB`, and the claim text is already ahead of the decision: "hb_hal_nfc_poll()
  now sends InListPassiveTarget and parses the answer (hb_pn532.c), so the path exists ... the app draws the
  reader's state, the button, and the uid it read. On the host harness the tag is scripted from
  HB_FAKE_NFC_UID, so a frame shows the con[tent]".
- **C15 IR TRANSMIT** - `HB_DEC_STUB`. "two boards carry the part - cardputer and t-embed-cc1101 both declare
  HB_DEV_IR in their manifests, and hb_caps.c gates the IR Lab on that bit - and no driver exists:
  hb_hal_ir_present() returns a constant false and hb_hal_ir_send_nec() records HB_ERR_NO_HW".

## What the tree actually holds

| capability | path in the tree | gap |
| --- | --- | --- |
| C12 | `hb_hal_subghz_present()` probes the CC1101 VERSION register; `hb_hal_subghz_status()` returns text. Host: `present()` returns true, status says "CC1101 answers on SPI, no receive path yet" | no receive call, no frame, no refusal that distinguishes "no module" from "module, nothing in the air" |
| C14 | `hb_hal_nfc_poll()` → `hb_pn532_read_uid()` over I2C at 0x24, with four distinct answers already drawn in `app_nfc.c` (uid, no reader, no tag, reader did not answer) | the decision is still STUB; there is no control that can fail, and nothing proves the drawn uid came from the bus rather than a constant |
| C15 | `hb_hal_ir_present()` is a constant false, `hb_hal_ir_send_nec()` returns `HB_ERR_NO_HW`; two manifests declare `HB_DEV_IR` | the driver does not exist |

The "touch block": the tree has no touch API at all. `hb_hal.h` exposes no pointer or touch call, input is
`hb_hal_input` (keys and the encoder), and Q638 records what that costs - every control reachable only through
`LV_EVENT_CLICKED` on a no-touch board is a control with no path to it. So the phrase names either (a) a block
on the glass that reports the input model a board has, or (b) a build of touch input for the boards that have a
panel. The plan below does not guess between them; see the question at the end.

## The standard each of the three has to meet

From the assignment, and the same for all three: a path the harness can drive, a control that can fail, and
the row proved on a frame or on a rule - with the refusal distinguishing the states a person can be in, and the
probe running every cycle rather than latching at boot.

1. **Harness-drivable path.** The host stub must be able to produce the thing the device would produce: a
   received packet for C12, a tag's uid for C14, an emitted NEC frame for C15. What the stub produces is a
   fixture and the frame says so, the way every other harness frame does.
2. **A control that can fail.** Each needs a plant that makes the page claim a fact the bus did not produce,
   and the checker must go red on it: for C12 a constant packet in the HAL with no bus read; for C14 a
   constant uid in the app instead of the poll's answer; for C15 `send_nec` returning `HB_OK` without emitting.
   A control whose plant leaves the checker green proves the checker is not an instrument.
3. **The row proved on a frame or a rule.** C12 and C15 move from `HB_DEC_STUB` only when a frame shows the
   received bytes or the emitted symbols, and a checker compares the drawn text against what the harness
   injected. C14 is the cheapest: the path exists, so the work is the frame, the checker and the control, and
   then the decision moves to BUILT.

## Plan, in cost order

**C14 first (cheapest, and it is the one whose path already exists).** Keep `hb_hal_nfc_poll` as the only
source of the uid. Add a checker that reads the frame record, finds the drawn uid and the harness's own
`HB_FAKE_NFC_UID` for that render, and fails when they differ or when the page draws a uid on a render where
the harness injected no tag. Plant: `app_nfc.c` draws a literal uid instead of `uid`. That plant must fail the
checker. Then C14's decision moves to `HB_DEC_BUILT` with the frame and the control named in the row.

**C12 second.** Add to the HAL one call with the two refusals the person can be in: no module on the bus, and
a module with nothing in the air inside the window. Configure the CC1101 for a band, poll the receive state,
read the FIFO, return bytes and RSSI. The app draws the frame as hex, its length and its RSSI, or the refusal
sentence for the state it is in. The host stub scripts one known frame (433.92 MHz, the same shape as a real
remote) and a second render with an empty air. Checker: the drawn hex equals the injected bytes, the length
equals their count, and the empty-air render draws the empty sentence rather than a zero-length frame. Plant:
the HAL returns a fixed packet without a bus read.

**C15 third.** Implement `hb_hal_ir_present()` from the manifest's `HB_DEV_IR` bit and `hb_hal_ir_send_nec()`
against the board's emitter pin (RMT on the parts that have it). The app draws "sending" and then the result
the HAL returned, never "sent" on its own. Host stub records the symbol timings it was asked for. Checker: NEC
timings for the address and command drawn, and no "sent" on a board whose manifest has no `HB_DEV_IR`. Plant:
`send_nec` returns `HB_OK` and emits nothing.

## Critical read of this plan, before any of it is written

- The three checks all compare drawn text against what the harness injected, so all three are frame checkers
  and all three need a gate line that writes the frames it reads. That is one gate line and one render
  directory per checker, not three sweeps.
- C12's receive window is a timing question the harness cannot answer: the stub answers immediately, the real
  part may not. The frame must therefore not claim a latency, and the row must say the timing is unproven.
- C15's NEC timing is only as good as the stub's record: the checker proves the app asked for the right
  symbols, not that the emitter produced them. The row says so, in the same words the register uses elsewhere
  for a host-only proof.
- C14's uid is already scripted from `HB_FAKE_NFC_UID`, so the checker has an independent source to compare
  against. If it read the uid out of the same record the app wrote, it would be comparing a value to itself -
  the defect this audit keeps finding.

## The one question the tree cannot answer

What does the "touch block" name? The two readings are a block on the glass reporting the input model a board
has, or touch input built for the boards that carry a panel. They are different pieces of work and the first is
a frame while the second is a driver plus an input path plus the Q638 rule. Nothing in the tree, the register
or this session's memory settles which one the reviewer meant.
