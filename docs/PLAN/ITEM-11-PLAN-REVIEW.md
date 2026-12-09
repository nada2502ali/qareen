# Item 11 plan review - reading the plan against what it will have to prove

Against `docs/PLAN/ITEM-11-PLAN.md` at `a7838c3`. Five flaws, four of them in the instrument the plan
proposes, one in what the plan claims to have proved. Each is written with the fix it takes, and the
plan is amended where the fix changes it.

## 1. Rule 1 would pass the exact defect it exists to catch

As written, rule 1 accepts an effect with a call site of `hb_gate_check*` **or** `hb_effect_run_gated`
**or** `hb_effect_record`. `hb_effect_record` is the *outcome* record, not the decision. The defect that
created this row's neighbour Q41 was precisely a path that called `hb_hal_gpio_write()` and then
`hb_effect_record()` - a record describing an action nothing authorised. Rule 1 as drafted would call
that effect "decided".

**Fix:** rule 1 accepts a *decision* call site only: `hb_gate_check`, `hb_gate_check_target`,
`hb_effect_run_gated`, `console_write_effect`. A call site of `hb_effect_record` alone does not satisfy
it, and the checker says so in its failure message so the next reader does not "fix" it by adding a
record.

## 2. Rule 3 can be satisfied by gating something else

"Every `hb_hal_*` world-writing call sits inside a function passed to `hb_effect_run_gated`" is a fact
about the function, not about the effect. `body_drive` could be passed to
`hb_effect_run_gated(HB_EFFECT_CONSOLE_WRITE, ...)` and rule 3 would pass while a GPIO drive ran under
the console's authority. The instrument would certify the wrong thing - the failure mode this tree has
hit before, a fixture that builds the precondition the code needs.

**Fix:** rule 3 requires the gated call in the same function to name the effect the HAL call belongs
to, from a table the checker owns (`hb_hal_gpio_write` → `HB_EFFECT_GPIO_DRIVE`), and fails on a
mismatch. The table is the one place the mapping is written; a new HAL write function without a table
row fails as unclassified rather than passing silently.

## 3. Rule 3's function-name test does not survive a callback

`hb_effect_run_gated(effect, ..., body, ctx, ...)` takes a function pointer. A HAL call inside `body` is
covered. A HAL call inside a helper `body` calls - `body_drive` calling `pin_move()` which calls
`hb_hal_gpio_write()` - is not, and the checker as drafted would report the helper as an ungated call
site. That is a false red, which is cheaper than a false green but still a checker that lies.

**Fix:** rule 3 follows one level of same-file static call from a gated body, and reports a call site
it cannot place as "unplaced" rather than "ungated", so the two states are never confused in a report.

## 4. The runtime assertion of rule 2 needs a home that exists

The plan says "a runtime assertion in the host harness (`test_effect.c`)" without checking that the
suite can reach `hb_gate_check` with a chosen authority and a chosen effect. That is a claim about the
harness, and this tree has been bitten by harness claims before.

**Fix, before code:** read `host/tests/` for the existing effect/gate suite and confirm it links
`hb_gate.c` and can call `hb_gate_check_target` for every effect and authority. If it cannot, the
refusal table is proved by a generated exhaustive test (twelve effects × four authorities, compiled
from the same list the enum uses) rather than by a hand-written case, and the plan says which.

## 5. The plan claims more proof than the card-write reading can have

Decision 1 ("`CARD_WRITE` means a card write whose payload an authority supplied, and the inbox upload
is the only such path") is a reading, and the plan's three rules do not instrument it. Rules 1 and 3
are about effects and HAL calls; none of them can tell a payload that came from a socket from one the
device composed. A reader could take "no sixth write path" as proved by this row when the card-write
half of it is argued, not proved.

**Fix:** the plan states the limit and the instrument that would close it: the web handler is the only
place in `src/` that writes bytes it received on a socket, and a checker can assert that every
`httpd_resp_send`/receive-to-file path in `hb_web.c` passes the gate before its `fopen`. That is a
source rule about one file, and it belongs in this row because it is the half of the claim the three
general rules cannot reach.

## 6. The review's own step 0 overturned decision 2

Reading the host suite for rule 2's home (`test_gate.c` already iterates every effect, and
`host/tests/cbmc/gate_per_effect.c:31` carries `P1_ERASE refused class is not ALLOW`) showed that
`ERASE` is not an unreachable member: the gate refuses it today by the class path, and a CBMC proof
says so. Deleting it would have deleted a machine-checked refusal and the slot a future erase must
declare in. The plan now keeps `ERASE` as a refused-by-decision effect beside `RADIO_TX` and `IR_TX`.
This is the review doing what it exists for, and it is recorded because the first draft was wrong.

## What survives the review

- The reading itself: the device's own record-keeping writes are not effects. Nothing in the review
  contradicts it, and decision 1 is what makes the row affordable.
- `ERASE` leaving the enum: two static-asserted rows, reversible in two lines.
- `RADIO_TX` and `IR_TX` staying and being refused for every authority: the register names them, and
  rule 2 is the right way to prove the refusal once it has a home (flaw 4).
- The order of the steps. Rule 4 (the web-file rule) is added to step 3's checker rather than made a
  step of its own.

## Amended steps

1. `ERASE` out of the enum, both lists and `hb_gate_effect_name`; build.
2. `RADIO_TX` and `IR_TX` refused for every authority, with the reason at the table row.
3. Read the host suite for rule 2's home first; then `check_effects.py` with rules 1-3 and the web-file
   rule, its self-test, the `effects` gate, and the plants red before the code.
4. `docs/PLAN/ITEM-11-REVIEW.md`; queue row closed with the numbers.
