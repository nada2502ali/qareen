# Item 11 plan - what the gate decides, and how the tree proves it

From `docs/PLAN/ITEM-11-STUDY.md` at `57f3f09`. The study found the row's premise stale: `CARD_WRITE` is
gated, and of the three left none is an ungated capability (`RADIO_TX` is refused by the register,
`IR_TX` is a register stub, `ERASE` names no claim). This plan is written against what the tree is
now, not against the row's wording.

## The reading this plan takes

**The gate decides effects whose content or target comes from an authority outside the device.** That
is the line, and it is a line the tree already draws without saying it:

- an app launch, because a scope decides which apps an engagement may use (`SCOPED_APP`);
- a GPIO drive, a console write, a lock change, because a person or a token asks for them
  (`GPIO_DRIVE`, `CONSOLE_WRITE`, `LOCK_SET`);
- a card write whose payload arrived from the network, because the payload is somebody else's
  (`CARD_WRITE`, `hb_web.c:231`);
- the six actions the register refuses (`DEAUTH`, `JAM`, `CRED_CAPTURE`, `FLOOD`, `RADIO_TX`, `IR_TX`).

The device's own bookkeeping writes are **not** effects: the log (`hb_log.c`), the evidence chain
(`hb_evidence.c`), the store (`hb_store.c`), the baseline (`hb_baseline.c`). They are how the device
records what it decided. Gating them would make the device unable to write the record that allowed
the write, and a gate whose own record needs a token is a gate that cannot be audited after a refusal.

Consequences, taken as decisions:

1. **`CARD_WRITE` means a card write whose payload an authority supplied.** The inbox upload is the
   only such path in the tree and it is gated. The other five `fopen(...,"wb")` sites are the device's
   own record-keeping and stay ungated, by this reading, not by omission. Recorded in the queue row.
2. **`ERASE` stays, refused by decision.** The first draft of this plan removed it: no implementation,
   no caller, no claim row in `hb_claims.h`. Reading the proofs before the code changed the answer.
   `host/tests/cbmc/gate_per_effect.c:31` already carries a refusal proof for `HB_EFFECT_ERASE`
   (`P1_ERASE refused class is not ALLOW`), and `hb_gate.h:226` gives it `HB_PERM_SYS_ADMIN`, so the
   gate refuses it today by the class path - an effect with no claim row is refused before any
   authority is read. Deleting it would delete a machine-checked refusal and the slot a future erase
   must declare its authority and target in. It is a refused-by-decision effect exactly like
   `RADIO_TX` and `IR_TX`, and rule 1's declared list names all three.
3. **`RADIO_TX` stays and is refused for every authority; `IR_TX` and `ERASE` stay and are allowed under a
   covering token.** Measured while writing rule 2, not assumed: `RADIO_TX` (`C13` refused) and the four action
   classes deny every authority, while `IR_TX` (`C15` stub) and `ERASE` (no claim row) are allowed when a covering
   token is presented - what stops them is that nothing implements them, and the register is right to call a stub
   a stub: a test that forbade either from ever being allowed would forbid the feature it protects. What the row
   asks of a stub is that the call site consults the gate, names the effect, and is refused with no authority. The
   first draft of this plan said "`RADIO_TX` and `IR_TX` refused for every authority", which the test proved wrong
   before any code was written against it. The register names them (`C13`
   `HB_DEC_REFUSED`, `C15` `HB_DEC_STUB`), so they are the place a future call site must pass, and the
   gate must refuse them for every authority rather than falling through to a class that allows them.
   Today they are refused because nothing calls them, which is not the same fact.
4. **`BASELINE_SET` stays recorded-only.** The queue row already argues it: it cannot act on the world,
   it narrows what the device alerts on, and the record is what keeps it honest.

## The proof this row owes: no sixth write path

The row's own question, answered by an instrument rather than by a reading:

**`host/render/check_effects.py`**, a source-level checker with three rules.

- **Rule 1, every effect is decided or declared refused.** Every member of `hb_effect_t` either has a
  *decision* call site in `src/` (`hb_gate_check`, `hb_gate_check_target`, `hb_effect_run_gated`,
  `console_write_effect`), or appears in a declared list of effects the product refuses by decision. A
  call site of `hb_effect_record` alone does not satisfy it: the outcome record is not the decision, and
  a record describing an action nothing authorised is the defect next door (Q41). The failure message
  says so, so the next reader does not "fix" it by adding a record.
- **Rule 2, the refused ones refuse every authority.** For each effect in the refused list, the gate's
  decision is `HB_GATE_DENY` for each of the four authorities. This is a runtime assertion in the host
  harness (`test_effect.c`), not a reading of the switch: a table row that accepts `HB_AUTH_PASSIVE`
  by accident is exactly the failure mode the register's comment warns about.
- **Rule 3, every world-writing HAL call is inside a body gated for its own effect.** For each
  `hb_hal_*` function that writes to the world, every call site must sit in a function passed to
  `hb_effect_run_gated`, and that call must name the effect the HAL call belongs to, from a table the
  checker owns (`hb_hal_gpio_write` → `HB_EFFECT_GPIO_DRIVE`). A HAL write function with no table row
  fails as unclassified rather than passing. The check follows one level of same-file static call from
  a gated body, and a call site it cannot place is reported as *unplaced*, not as *ungated*: a false
  red is cheaper than a false green, but the two states must not be confused in a report. The check is
  textual on purpose - it answers "which function contains this call", which is a fact about the
  source, and it cannot be satisfied by a fixture that builds the precondition.
- **Rule 4, the socket path.** The web handler is the only place in `src/` that writes bytes it received
  on a socket, so `hb_web.c`'s receive-to-file path must pass the gate before its `fopen`. This is the
  half of "no sixth write path" that rules 1-3 cannot reach: they are about effects and HAL calls, and
  neither can tell a payload that came from a socket from one the device composed.

Red first, all three:

- Rule 1: delete `hb_effect_run_gated(HB_EFFECT_GPIO_DRIVE, ...)` from `app_gpio.c` → `GPIO_DRIVE`
  fails as undecided and undeclared.
- Rule 2: add `HB_AUTH_PASSIVE` to `RADIO_TX`'s row in `HB_EFFECT_AUTH_LIST` → the runtime assertion
  fails on the authority that now gets through.
- Rule 3: move `hb_hal_gpio_write()` out of `body_drive` into `app_gpio.c`'s option handler → the
  checker names the call site and the function that no longer gates it. And: change the gated call's
  effect to `HB_EFFECT_CONSOLE_WRITE` → the checker fails on the mismatch rather than passing.
- Rule 4: move the gate call below the `fopen` in `hb_web.c` → the checker names the file and the
  order.

## What this row does not do

- It does not gate the device's own record-keeping writes, by decision 1.
- It does not implement `ERASE`, `RADIO_TX` or `IR_TX`, and it does not delete them: all three are
  refused by decision, and the row's work is to make that decision visible and proved. Refusing to perform an action and refusing to
  decide about it are different, and only the second is this row.
- It does not change the token work. It establishes what a token would be stopping, which is the row's
  own "why here".

## Steps

0. Read `host/tests/` for rule 2's home before writing any of it: confirm a suite links `hb_gate.c` and
   can call `hb_gate_check_target` for a chosen effect and authority. If it cannot, rule 2 is an
   exhaustive generated test (twelve effects × four authorities, compiled from the same list the enum
   uses), and this plan says which before the code exists.
1. The refused-by-decision list: `RADIO_TX`, `IR_TX`, `ERASE`, each with the proof or the register row
   that makes it refused, and the reason at the table row.
2. `RADIO_TX` and `IR_TX` refused for every authority in `hb_gate_check_target`, with the reason at the
   table row; the host test asserts all four authorities.
3. `check_effects.py` with the four rules and its self-test; `effects` gate on the self-test; sweep
   and `make tests` clean.
4. `docs/PLAN/ITEM-11-REVIEW.md`; queue row 11 closed with the numbers.

## What this plan claims and does not claim

The three general rules prove that every effect is decided or declared refused, that the refused ones
refuse every authority, and that every world-writing HAL call runs inside a body gated for its own
effect. They do not prove the card-write reading; rule 4 covers the one file where a payload can arrive
from outside, and the reading itself remains an argument, recorded as one. The plan review
(`docs/PLAN/ITEM-11-PLAN-REVIEW.md`) is where that limit and the four instrument flaws are written down.

## Cost to reverse

Every decision above is a line or two in a table the compiler checks. The expensive one to undo would
be gating the record-keeping writes, and that is the one this plan does not do.
