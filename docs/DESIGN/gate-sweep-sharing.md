# One sweep per tree, read by every gate that reads frames

Q879 (closed at e861c860). Today's measurement: a full sweep at 540 frames takes 377 s on this box, and eight gates each render their own
(`hidden-content`, `bands`, `frames`, `ui-copy`, `band-drawn`, `refusal-reason`, `sweep`, `wifi-found`). That is the
better part of an hour of the set spent rendering the same 540 frames eight times, and it is also why a group of nine
gates read as nine defects when the cause was one missing line: each gate failed on its own account for something the
sweep had already said.

Main's decision, 2026-12-29: share the sweep, under three conditions.

1. **The sweep is a gate of its own.** It runs once per tree into a directory keyed by the tree and it carries the
   verdict. Everything that reads frames reads that directory, and reports "unavailable - the sweep did not run" rather
   than failing on its own account. Nine reds that are one cause become one red and eight stated dependencies.
2. **The directory is immutable for the run.** Read-only for readers. A gate that writes into it, or a later gate that
   renders its own frames into the same path, is how frames come to depend on what ran before them. A gate that needs a
   different fixture says so in its name and gets its own tree.
3. **The key is the tree, not the clock.** Same tree, same directory: a re-run reads what the last run measured instead
   of measuring again, which is what makes the resume file honest.

## What changes

- `run.py` gains `SWEEP_GATE = "sweep"` and a `sweep_dir(here)` that is `/tmp/hb-sweep-<tree>`. The `sweep` gate's own
  command renders into it and its verdict is the tree's frame verdict.
- Every frame-reading gate's command is rewritten in the Makefile to read `${HB_SWEEP_DIR}` instead of rendering into a
  directory of its own, and to say `NOT RUN` (which the runner classifies as UNRUN) when the directory is missing or
  empty, with the sentence "the sweep did not run" - a reader that cannot read must not report a defect.
- `wifi-found` keeps its own tree, because it needs a different fixture (`HB_FAKE_APS_N=30`, `HB_NO_MANIFEST=1`); its
  gate name says so: it stays `wifi-found` and its command still renders its own, which is the exception the second
  condition allows and names.
- The directory is created by the sweep gate with the tree's name and is not removed by readers. A reader never writes
  to it.

## The tradeoff, stated

A gate that reads shared frames can no longer be run alone without the sweep having run: `--only band-drawn` on a cold
box now says "unavailable - the sweep did not run" instead of rendering and judging. That is the point - it is the same
statement the set makes about a gate whose cause is another gate - but it is a real change for anyone who used `--only`
to iterate on one checker, and the answer is `--only sweep,band-drawn`, which runs the sweep once and then the reader.

## What proves it

- The set's wall-clock on this tree, before and after, in seconds, said as two numbers rather than "faster".
- A planted reader gate whose sweep directory is missing: it must print "unavailable - the sweep did not run" and be
  classified UNRUN, not FAILED.
- The same frames, byte-identical: `frames` over the shared directory must read the same 540 frames and the same
  manifest as the sweep that produced them.
- On CI, the job's duration before and after, measured rather than assumed: the jobs may already run in parallel, and
  the local win does not have to transfer.
