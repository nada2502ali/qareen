# Q473: a renderer that cannot answer is reported as a renderer that lost its scenes

State: plan, measured at `be99bc0`. No code changed yet.

## The row, as the audit narrowed it

`sweep.sh:42` derives the app list from `./render apps` and `:45` the scene list from `./render scenes`.
A binary that exits non-zero for a board yields empty lists, so the 22 required scenes each fail as
`FAIL: scene ... is not in the renderer's table` at `:56`, and `:60` exits with
`sweep: the app registry is empty` - before the per-board lines at `:101`, `:118`, `:131`, which are the
only ones that name the board, ever run.

The audit's own probe narrowed it: a board that fails to render *while the renderer still answers
`apps` and `scenes`* is named correctly ("FAIL t-embed-cc1101: Q302 closed a monitor frame was refused",
221 frames, 10 failed, exit 1). So detection is not missing. The defect is the noise printed before the
right sentence, and it is smaller than the row first said.

## What I measured, and how

Two probes, both by planting a return in `main_render.c` and rebuilding.

Mine: `return 3` when `HB_BOARD` is `t-deck`, placed at the top of `main()`, so the renderer cannot
answer anything. `cd host/render && ./sweep.sh` exits 1 and prints 22 lines of
`FAIL: scene ... is not in the renderer's table`, then `sweep: the app registry is empty`. The word
`t-deck` appears nowhere in the output. Restore verified by a clean tree and the binary's sha equal
before and after.

The audit's: a failing board that leaves the renderer able to answer. That one is named.

So the two results differ because the plants differ, and both are right about what they saw. The row's
first draft described my case as if it were every case.

## What the fix is, and what it is not

Not: a rebuild of the per-board reporting path. It works when the renderer answers, and the audit
proved it.

Is: ask whether the renderer answered at all, before anything compares a scene. The tables are derived
twice, once each, and their exit status and emptiness are facts worth having:

- capture each call's status and output;
- if either call fails or returns nothing, print one line that names which call failed, its exit
  status, and that no scene can be compared, then exit non-zero;
- only then run the required-scene loop.

The 22 scene lines then cannot fire when the tables were never readable, and the sentence an operator
reads is the cause rather than a consequence. Everything else in the sweep stays exactly as it is.

## The red direction, first

Run at `be99bc0` with the plant `if (getenv("Q473_PLANT")) return 3;` at the top of `main()` in
`main_render.c`, rebuilt, then `Q473_PLANT=1 ./sweep.sh` from `host/render`.

Before the fix: sweep exit 1, **22** lines of `FAIL: scene ... is not in the renderer's table`, then
`sweep: the app registry is empty`. The board is named nowhere, and the sentence that names the real
condition is the last line of a 24-line report.

After the fix, same plant: exit 1 and exactly one line -

    FAIL: the renderer could not answer its own tables - ./render apps exited 3, ./render scenes exited 3, so no scene can be compared

Zero scene lines, zero registry lines. The clean run with the fix in place is unchanged:
`sweep: 270 frames, 0 failed`, exit 0.

Restore after both runs: `git checkout` the source, rebuild, `git status --porcelain` clean apart from
the intended edits, and the binary's sha equal to the one taken before the plant
(`4aaf2b2c746f0edc7a14dc6ecb63c2a18fc45f2511ec93da3ce188b2e1aeff3f`).

## The first plant, and why it was replaced

The first probe keyed the early return on `HB_BOARD` being `t-deck`, and the sweep failed with the same
cascade - but that plant cannot be the one a proof rests on: `./render apps` and `./render scenes` run
with no `HB_BOARD` set, so the plant's own condition is not what made them fail, and I could not say
which of the two mechanisms produced the output. The env-gated plant is inherited by the sweep's own
child processes, so every render it starts fails, and the cause of the cascade is then not in doubt.

## The old registry check

`[ -n "$APPS" ] || { echo "sweep: the app registry is empty"; exit 1; }` is removed, not left in place:
after the new check it can no longer fire, and a check that cannot fail is the shape this sweep is
being fixed for.

## The red direction, first (original text)

Before the fix: the plant above produces the 22-line cascade, and the check is that the *new* single
line is absent from that output. That is the failing direction, and it is recorded before the fix goes
in.

After the fix, same plant: one line naming `./render apps` (or `scenes`) and its status, no scene
lines, exit non-zero.

Restore: `git checkout` the source, rebuild, `git status --porcelain` empty, and the binary's sha equal
to the one taken before the plant. The sha is a check on my restore, not on somebody else's commit, and
it is only meaningful within one directory: the render binary embeds its build path
(`/downloads/hb/host/render`), so a build in a second directory is a different binary. Measured:
`3eb8339448b988ff63b2293598c674633bf7ccb485d37f84a04b26b654d110b0` in `/tmp/hb-b` against
`4aaf2b2c746f0edc7a14dc6ecb63c2a18fc45f2511ec93da3ce188b2e1aeff3f` here, same source, clean build.

## Why the comment cites the row by number

The number is in the ledger at `docs/AUDIT/register-open.txt:174`, so the comment in `sweep.sh` names
Q473 and the row and the code point at each other.
