# Item 11 review - what the gate decides, and what now proves it

The row: "the effects the gate only pretends to decide". Study at `57f3f09`, plan at `a7838c3`, plan
review at `5005f67`, rule 1 at `149d7e5`, rule 2 at `4ff80d1`, rules 3 and 4 at `79c75ec`.

## What the row said, and what the tree said

The row was written at `7aa811e`: four effects decided, `RADIO_TX` with no call site, `CARD_WRITE`
recorded as `HB_OK` on the web path instead of gated, `ERASE` with none, `IR_TX` gated behind a
function nothing called. Re-derived at `57f3f09`:

- `CARD_WRITE` is gated on the web path (`hb_web.c:231`, Q353 closed landed after the row was written), and
  its outcome record names the authority. That gap was already closed.
- `RADIO_TX` maps to `C13`, which the register declares refused.
- `IR_TX` maps to `C15`, which the register declares a stub.
- `ERASE` names no claim at all.

So the row was not three ungated capabilities. It was an enum and a gate header claiming to decide
twelve effects, of which several are effects the product has decided not to perform.

## The reading the row turns on

The gate decides effects whose content or target comes from an authority outside the device. The
device's own record-keeping writes - the log, the evidence chain, the store, the baseline - are not
effects: gating them would make the device unable to write the record that allowed the write, and a
gate whose own record needs a token cannot be audited after a refusal. That is not a reading invented
here; `hb_effect_id.h` already documents it beside `CARD_WRITE`.

## The four rules

`host/render/check_effects.py` plus one runtime assertion in `host/tests/test_gate.c`:

1. **Every effect is decided or declared refused.** Fourteen effects: seven have a decision call site,
   seven are declared refused by decision with the register row or the proof that makes them refused
   beside each. An outcome record does not count as a decision - a record describing an action nothing
   authorised is the Q41 defect.
2. **The refused ones deny every authority.** `RADIO_TX` and the four action classes are never
   `HB_GATE_ALLOW` under any of the four authorities, `HB_AUTH_PASSIVE` included. `IR_TX` and `ERASE`
   are deliberately not in that list (below).
3. **Every world-writing call is inside a body gated for its own effect.** One HAL write call site on
   the tree (`hb_hal_gpio_write` in `app_gpio.c`'s `body_drive`), inside a body gated for
   `HB_EFFECT_GPIO_DRIVE`. A HAL write function with no table row fails as unclassified; a call site the
   checker cannot place is reported as *unplaced*, not *ungated*; one level of the call graph is
   followed, in the direction that matters (a helper called from a gated body).
4. **A file that receives on a socket asks the gate before it opens a file for writing.** One such file
   (`hb_web.c`), gate at 231, write at 289.

## What rule 2 found, and what the answer was

Rule 2 ran red first, at 206 checks with two failures naming `IR_TX` and `ERASE`: with everything
granted and a covering token, the gate **allows** both. The first response was to call that a register
gap. It is not. A stub is something the product intends to do and has not built - infrared has an
application page, and erasing is an operation the device will need - so a test forbidding either from
ever being allowed would forbid the feature it is protecting, and would go red for the wrong reason the
day somebody implemented one. The assertion now asks the row's own question of a stub: the call site
consults the gate, the effect is named, and with no authority it is refused.

What survives is the sentence worth keeping: **what stops an infrared transmit or an erase on this
device today is that nothing implements either, not the gate.**

## What the instruments got wrong on the way, all recorded

- Rule 1's parser reported "no members" for an enum header full of them, because the enum's opening
  line is spelled differently from what the first draft assumed.
- There are five decision surfaces, not four: `hb_hal_radio_acquire()` is where the gate is asked which
  effect an app is about to perform with a radio.
- Rule 3's first draft walked the call graph the wrong way (what a helper calls, instead of who calls
  it); its own self-test caught it.
- Rule 3's HAL naming rule first matched `has_driver` as a write, which reported a query as a write path.
- Rule 4's first run was a false red on `hb_web.c`'s download handler, which opens a capture `"rb"`: a
  read is not a write path, and the mode is now part of the rule.
- The plan's decision to delete `ERASE` from the enum was wrong, and reading the CBMC proof before
  writing code is what caught it: `P1_ERASE refused class is not ALLOW` already exists.

## Evidence

- Plants, all red on the code as it was: an effect's decision call site renamed (rule 1, names the
  effect); a refused effect allowed under an authority (rule 2, names the effect and the authority); a
  HAL write moved outside the gated body (rule 3, names file, line and function); a HAL write function
  removed from the table (rule 3, unclassified); the gate moved below the `fopen` (rule 4, names the
  order).
- Self-tests: 5 of 5 for rule 1, 5 of 5 for rule 3, 5 of 5 for rule 4, each including the empty case
  that must fail.
- `make -s tests`: gates **42 of 42**, suites **62 of 62** ran, 0 failed, 0 skipped.
- `push.sh`: gates 39 of 39 (its fast set), suites 62 of 62, device build ok, `build/qareen.bin`
  1707408 bytes.

## What this row does not prove

- Rule 3 is a source rule about the files in `src/`. A write that reached the world through a function
  pointer, or from a file outside `src/`, would not be seen by it. The tree has one world-writing HAL
  call site, so the surface is small, but the limit is real and is written here rather than assumed
  away.
- The card-write reading is an argument; rule 4 covers the one file where a payload can arrive from
  outside, and nothing proves that a future file could not open a write path without receiving on a
  socket. Rule 1 would catch it as an undecided effect only if it went through the enum.
- `IR_TX` and `ERASE` are unimplemented, so their call sites do not exist to be checked. Rule 3's table
  is where their first call site will be judged, and a missing table row fails rather than passes.
