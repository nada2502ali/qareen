# Item 3: a record for every refusal and every failed write

Measured at `7492a37`, before any change. Two of the row's three claims hold as written, one does not, and the one that
does not is the more interesting.

**The gate does record its refusals.** `hb_gate_check_target()` calls `record_decision()` for every decision, allow and
refuse alike, and `record_decision()` writes through `hb_evidence_write("authz", ...)`. So "refusals inside the gate are
written down" is true of the decision path as a whole, not only of the allowed ones.

**One refusal is not recorded, and it is not the one the row names.** `record_decision()` returns
`HB_GATE_REFUSED_SCOPE` before building anything when the token's case id and the evidence case disagree - deliberately,
because a record filed under a case the token does not name reads as authorisation for work the token never covered.
That refusal is logged and counted and leaves nothing on the card. It is the honest choice for that case and it is
still a refusal with no record, which is what the row is about.

**The row's own example - a target refused for being outside the authorised network - needs reproducing.** The path
that decides it is `hb_gate_eval()` returning `HB_GATE_REFUSED_SCOPE` for a target the token does not cover, and
`record_decision()` is then called with that decision like any other, so on the reading of the code it IS recorded.
Either the row is describing a path I have not found, or it is stale. The next step is a suite that drives an
out-of-scope target through `hb_gate_check_target()` on the host and asserts the record exists - if it does, the claim
is stale and the row says so; if it does not, the suite has found the path.

**The effect record's drop is a live path, and the gate's is not.** `hb_effect.c`'s `write_record()` builds into
`HB_EFFECT_REC_CAP` and, when the build does not fit, logs and returns - the action has already run, so the record of
it is lost. `hb_gate.c` has a static assert proving its buffer holds the worst case, which is why its guard is "a guard
against a future field rather than a claim about today". The effect record has no such assert. Closing it is the same
shape: compute the worst case from the bounded fields, assert it, and the drop branch becomes a bug-catcher rather than
a live path. That is the part of this row that can close without the Q449 mapping work.

**What is left for the second half.** The Q449 mapping - `observed = proof && proof->proved`, `effect_ran = (result ==
HB_OK)`, and the token, operator, mode and clock reads - still sits inside `#ifndef HB_HOST_BUILD` in `write_record`,
so a host test can prove the builder formats what it is handed and nothing compiles the code that decides what it is
handed. Lifting it into a host-compiled function with the device reads passed in is the fix, and the sink stays
device-only.

## The effect record's buffer landed

`hb_effect.c` now names its format (`HB_EFFECT_REC_FMT`), states the worst case it can produce (`680` bytes: 267 of
the format's own text, every string field at its array size minus one, the integers at their widest decimal, and
`source` at the longest string any caller passes today), and asserts that `HB_EFFECT_REC_CAP` holds it. The shape is
the one `hb_gate_record.c` already used for the authorisation record.

The drop below the build is now a guard against a future field rather than a live path: an action that happens with no
record of it is the one defect in this chain that no later pass can repair.

`host/tests/test_effect_rec_cap.c` fills every field to the bound its type carries, requires the build to fit with room
to spare, and requires a buffer one byte short to be refused with `HB_ERR_CAP` rather than truncated. Proved red by
lowering the cap to 600: the static assertion fires with its own sentence. Restored, 5 of 5.

What is left in item 3 is the out-of-scope suite that settles the row's own example, and the Q449 mapping lift.

## The two halves are one job, and that is why the row's example cannot be settled first

The out-of-scope suite cannot observe a record on the host, because `record_decision()` - the function that builds and
writes the authorisation record, refusals included - sits inside `#ifndef HB_HOST_BUILD`. A host build of
`hb_gate_check_target()` returns the decision and writes nothing, so a suite asserting "the refusal was recorded" would
be asserting about code the host does not compile. That is the Q449 defect itself, one level up from where the row
names it.

So the order inside this item is forced: lift the mapping out of the device-only block first, then the suite can drive
an out-of-scope target through the gate and assert what the record says. The row treats "settle the example" and "lift
the mapping" as two pieces; they are one, and doing them in the other order would produce a suite that proves nothing.

Measured at `f9027e5`.
