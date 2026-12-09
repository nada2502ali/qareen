# Q531 closed + Q532 closed: the bound is the record, and the rule gets a gate line

One commit, because both rows are the same defect seen from two sides: a rule that exists in the code and is asked
by nothing. Q531 closed's rule is measured before the write and enforced after it; Q532 closed's is written and called from no gate.

## Q531 closed, what is wrong

`hb_evidence_write` formats the metadata JSON twice: once with `snprintf(NULL, 0, ...)` to size it before anything is
created (Q126), and once to write it. The two calls passed different values - argument 0 the caller's `filename`
against the derived `fname`, argument 7 `(long)0` against the real clock, argument 9 `0ULL` against the monotonic
read, and a placeholder digest standing in for the real one. So the bound was shorter than the record it bounded, and
the only authoritative check ran after the artifact had been renamed into place: the orphan Q126 exists to prevent.

## The shape that works

The digest is computed from the data and length before the pre-flight, so it can move above it. The record is then
formatted **once** into a buffer, its returned length is checked against `HB_CHAIN_RECORD_MAX`, and those same bytes
are written after the artifact lands. One format string, one argument list, nothing left to drift. The Q126 property
survives: nothing is created until the format has returned and its length has been checked.

## Q544, why the checker cannot judge it

`check_record_width.py` compares a measuring call with a writing call pairwise and requires at least two. With one
call it reports "found 1 metadata snprintf calls, expected at least 2 (measure and write)" - a statement about the
code's shape, not about whether the bytes written are the bytes that were bounded. Keeping it green would mean
keeping the drift. So the property moves to a runtime fact the tree can test:

- `hb_evidence_last_meta_len()` (host-only) returns the length the pre-flight accepted.
- `test_evidence.c` writes a record whose fields are at their widest - the longest `source_app`, scope id, case name,
  file name and a ten-digit clock - then reads the metadata file back and asserts its length equals the accepted
  length.
- Both directions: the assertion is proven red first by making the written record differ by one field (the planted
  defect), then green on the one-formatter code.
- `check_record_width.py` is retired, not left certifying code it cannot read: it comes out of
  `gate-coverage-baseline.txt` and is deleted with the reason recorded in the commit, or narrowed to shapes it can
  still judge. Decided in the commit, not here.

## Q532 closed, the missing line

`check_scope_record.py` names three scope-lifecycle sites that reach no record path; the audit added a record call to
a scratch copy of `hb_scope_begin` and the count dropped from 3 of 3 to 2 of 3, so the checker works and the wiring is
the gap. `host/render/Makefile`'s GATES block carries `scope-id` and not `scope-record`; the checker's own docstring
says to add `scope-record="python3 ../tests/check_scope_record.py"`. That is the whole of Q532 closed's gate half; the three
sites are then fixed and the count goes to 0 of 3 with the failing direction proven first.

## State

The one-formatter change is in the working tree, not committed: it compiles, and `check_record_width` is red on it,
which is the expected direction for a row whose guard is being replaced rather than satisfied.
