# Item: Q370 closed, the metadata width measured on a different record than the one written

## The defect

`hb_evidence_record()` measures the metadata line with `snprintf(NULL, 0, ...)` before anything is
written, refuses the record if the measured length will not fit `HB_CHAIN_RECORD_MAX`, and then writes
the record with a second `snprintf` whose argument list is not the same one. Three pairs disagree
(`hb_evidence.c:575` against the write below it):

| argument | measurement | write | why it matters |
| --- | --- | --- | --- |
| 0 | `filename` | `fname` | `fname` is built from `filename` with the stem cut to 16 bytes, so the measurement bounds a longer string than the write uses. Conservative here, but nothing in the code says so and the next change to the name rule can turn it the other way. |
| 7 | `(long)0` | `(long)t` | a time_t is 19 characters at most on this target; `0` is 1. The measurement under-bounds the record by up to 18 bytes. |
| 9 | `0ULL` | `(unsigned long long)(esp_timer_get_time() / 1000)` | a monotonic millisecond is up to 19 digits; `0` is 1. Under-bounds by up to 18 bytes. |

The bound exists to refuse a record before it is created, so a measurement that under-bounds it is the
one failure mode the guard was written to prevent: a record that passes the check and then does not
fit, leaving a partial write.

## What the fix is

Read the values once, before the measurement, and use those values in both calls:

1. Move the name construction (`fname`, today at line 621) above the measurement block, so the
   measurement measures the record that will be written.
2. Read the clock once before the measurement: `time_t t = (time_t)hb_time_unix();` and
   `uint64_t mono_ms = (uint64_t)(esp_timer_get_time() / 1000);`, and pass `(long)t` and
   `(unsigned long long)mono_ms` in both calls. The write keeps using the same two variables, so the
   record and its measurement cannot drift apart again without the code moving the read.
3. The two allowlisted pairs stay, with their reasons: the digest placeholder against the digest (both
   64 characters by construction) and `hb_time_source_str()` against `tsrc` (assigned from the same
   call immediately above the write).

## How it is proved

* `host/tests/check_record_width.py` is red at `2b3631c` on the three pairs above and green after the
  fix. That is the instrument, and it is wired as a gate in the same commit, because a checker that is
  red at HEAD must not be wired before its subject is fixed and must not be left unwired after it is.
* The negative stays in the tree: the checker's allowlist may only shrink, and its own docstring states
  what it cannot see (it compares expressions, not the widest value each can carry). The suites cover
  the other half: a record whose fields are at their widest still fits, and one that cannot fit is
  refused before the first write.
* Replayable from the repository alone: `QAREEN_ROOT=<repo> python3 host/tests/check_record_width.py`
  prints the three pairs by name and position, and the gate names the commit it ran on.

## What this item does not claim

A width check on one call site does not prove every record fits: the format is one string in one
function today, and the checker finds the measuring call by the field it carries (`monotonic_ms`). A
second record format added elsewhere would not be found. That limit is written here rather than left
for a reader to discover.
