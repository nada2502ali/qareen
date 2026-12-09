# ITEM Q321 closed / Q532 closed - a scope's lifecycle reaches the record path

Plan, written before the code, for the decision recorded as D136. Nothing here is landed yet.

## The rows

- **Q321 closed** (rule): `hb_scope.c` calls no record path, and three sites change the scope's active state -
  `hb_scope_begin()`, `hb_scope_install_token()`, and `hb_scope_active()`, which closes an expired scope lazily.
  `host/tests/check_scope_record.py` is red on all three ("3 of 3 scope-lifecycle sites are silent").
  Close condition: measured as counts. A session that calls `hb_scope_active()` a thousand times with no transition
  adds nothing; a session with one begin and one expiry adds exactly two.
- **Q532 closed** (read): the same lifecycle, plus the reason it went unseen - `check_records` (in the gate) reports
  "4 state-changing calls, every one reaches a record path" while `check_scope_record` (not in the gate) reports the
  opposite, so two checkers answer one question and only the green one runs. Close condition: begin, install and end
  each reach a record path or each state in one place why they cannot; `check_records` counts the lifecycle sites
  rather than a list of four; and `check_scope_record` runs in the gate so the two cannot disagree again.

## The decision (D136)

The transition is recorded through `hb_evidence_write` as its own record type, not through the effect log. The
condition attached to the decision: the record type is covered by the gate in the same commit that lands it.

## Shape of the record

`hb_trust.c:230` is the precedent for a record type that is not an effect: `hb_evidence_write(name, text, n, "trust",
NULL, 0)`. The scope record follows it, with the fields the gate will check:

    {"event":"scope-open","before":"none","after":"requested","id":"ASM-0001","name":"...","cidr":"..."}
    {"event":"scope-install","before":"requested","after":"authorised","id":"...","token":"...","mode":"..."}
    {"event":"scope-end","before":"authorised","after":"none","id":"...","reason":"operator|expired"}

`before` and `after` are the invariant: the gate fails when either is missing, and a record whose `after` does not
match the state the module holds is a false record.

## Steps

1. **One writer, three call sites.** A static `scope_record(const char *event, const char *before, const char
   *after, const char *reason)` in `hb_scope.c` that formats the record and calls `hb_evidence_write("scope", ...)`.
   Called once from `hb_scope_begin` (after the id is assigned), once from `hb_scope_install_token` (after the token
   is verified and the state is set), and once from each of the two end paths - `hb_scope_end()` and the lazy expiry
   inside `hb_scope_active()`. Nothing on the read path outside a transition.
2. **The count assertions.** In `test_scope.c` (which already has a stub for the record service): a session that
   calls `hb_scope_active()` a thousand times with no transition adds zero records; one begin plus one expiry adds
   exactly two. Prove both red on the pre-fix tree - before the change the count is zero in every case, so the
   "one begin and one expiry adds two" check is red and the "a thousand reads add nothing" check passes trivially.
   The pair is only an instrument when both are asserted together.
3. **The gate for the record type.** A checker, `host/tests/check_scope_record_gate.py` (or the same file grown),
   that reads `hb_scope.c` and fails when: a transition site writes no record; a record call carries no `before` or
   no `after`; the number of `hb_evidence_write("scope"` call sites is zero (an empty set is not a pass); or a
   record is written from a site that is not a transition. `--selftest` proves it red on a copy with the record
   removed, on one with `after` dropped, and on one that writes per call.
4. **Wire the two checkers so they cannot disagree.** Add `scope-record="python3 ../tests/check_scope_record.py"`
   to the `GATES` block in `host/render/Makefile` beside the others, add `hb_evidence_write(` to `RECORD_PATHS` in
   `check_records.py`, and change its `STATE_CALLS` entry for the scope from the two calls to the three lifecycle
   sites. The baseline entry that excuses `check_scope_record.py` comes out of `gate-coverage-baseline.txt`.
5. **Device build.** `hb_scope.c` gains a call into the evidence writer; the device build is the check that the
   dependency exists on the real target and not only in the host harness.

## Order of proof

Failing direction first, for each: the count assertions red on the pre-fix tree, the gate checker red on a copy with
each invariant broken, then green with the fix, then the full gate set and the device build before the commit.

## Open questions for the parent

None blocking. The record type name ("scope") and the field set are the smallest that carries the before and after
states; if the evidence reader is meant to treat scope records as its own kind rather than by name, that is a change
to the reader, not to this plan.
