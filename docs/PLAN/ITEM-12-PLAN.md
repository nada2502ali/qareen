# Item 12 plan - live status is derived, records are left alone

From `docs/PLAN/ITEM-12-STUDY.md` at `b577f91`. The row is not "make every number match the tree". It is
"a status page must not be able to drift, and a record must not be rewritten to match today".

## Decision 1: which pages are live status

A page is live status when a person reads it to learn what the tree does now. The list is closed, lives
in one place (the checker's table), and a page joins it only with the command that derives each number it
quotes:

| page | what it says about now | derived from |
| --- | --- | --- |
| `docs/GATES.md` | what each check prints when it passes | the suite and gate lists the Makefile already holds, and each target's own summary line |
| `docs/UI/REFERENCE-CHECKS.md` | what the sweep is green at | the renderer's scene and app tables × the board list, which is what the sweep itself counts |
| `docs/PHASES.md` | which board and driver exist | the tree: the files and the manifests, not a person's memory |
| `docs/PLAN-MASTER.md` | the plan and where it stands | the queue's own header, for the count of what is open |

Everything else is a record and is never rewritten: `docs/DECISIONS.md`, closed queue rows, commit
messages, every `ITEM-*.md` review. The checker must not have a mode that rewrites them, so that the
distinction is structural rather than a rule someone has to remember.

## Decision 2: the phase story

Three documents number the work three ways, and none of them is wrong - they answer different questions:

- `docs/PLAN-MASTER.md`'s Phase 0 to 5 is the product's roadmap: bring-up, the radio work, the
  station, release. It moves when the product moves.
- `docs/PLAN/QUEUE-FOUR-PHASES.md` is the replaced ordering, kept as a record of how the work was
  ordered before the audit landed. It is a record and is not edited.
- `docs/PLAN/QUEUE.md`'s bands are the live ordering: what to do next, and why in that order.

So the phase number is **not** a statement about where the product stands, and the pages must stop
implying it is. Each of the three carries one sentence saying which question it answers and pointing at
the live one. That is the whole of "one numbering": one live ordering (the queue), one roadmap (the
master plan), one record of the ordering that was replaced - and a sentence on each so a reader cannot
mistake one for another.

`PHASES.md`'s status table is a different thing and is live status: it says which drivers exist, and it
is corrected from the tree.

## The mechanism

`host/tests/gen_docs_counts.py`, modelled on `gen_counts.py`, which already does this for the queue
header and whose docstring records why a hand-written count is not worth having.

- Each live-status page carries a generated block: a small table of `name | value | source`, between
  two markers the checker owns. Prose in the page refers to the block rather than repeating the number.
- `--check` recomputes every value and fails when a block disagrees, naming the page, the row and both
  numbers. `--write` rewrites the blocks; it is never run by a gate.
- The values are computed from what the tree holds, never by running the command that prints them:
  running `make tests` from inside `make tests` is recursion, and a checker that runs the sweep to learn
  the frame count costs a sweep on every push. Suite count and gate count come from the Makefile's own
  lists. **The frame count leaves the pages.** Measured while starting step 1: `./render scenes` answers
  24 and `./render apps` answers 16, so a board's frames are not `scenes + apps` - the last board of a
  full sweep wrote 48 frames and the sweep printed 275 over five boards, which is 55 apiece, so the
  per-board count depends on what each board's fixtures render. That is a property of a run, not of the
  tree, and no source derivation reproduces it without running the sweep. A page that quotes it will
  drift by design, so the page stops quoting it: "the sweep is green on every board the manifests
  declare, excluding any board with no panel size" is true, checkable by reading the manifests, and
  cannot go stale. This is the plan's own rule - a number no derivation can reach leaves the page -
  applied to the number the plan was written to keep.
- Per-target numbers (`applayer: 5 cases, 22 checks`) are rows too, read from the target's own case and
  check tables as data. A target whose numbers cannot be read as data leaves the block, and its number
  leaves the page with it.
- The gate `doc-counts` runs `--check`, and it runs in the fast set, because a status page that drifts
  is the row's whole subject. It does not run the render binary or any other gate: every value is read
  from source, so the gate has no order dependency in a set whose order is a make variable.

If a page quotes a number no derivation can reach, the number leaves the page. That is the rule that
keeps this from growing a hand-maintained exception list.

## Red first

1. Change one value in a generated block by hand → `--check` fails naming the page and both numbers.
2. Delete a block's markers → `--check` fails as "no block", not as "no drift": an absent block is not
   a passing page.
3. Add a suite source to the tree without touching a page → `--check` fails, because the suite count is
   derived and the page still quotes the old one.
4. Point the block at a page not on the live-status list → the checker refuses the row. And the other
   direction: a page with markers that is not in the table fails too, so a record cannot become live
   status by editing one file - both the page and the table have to change.

## Steps

1. The derivable values only: suite count and gate count from the Makefile's lists, effect count from
   the enum, board and app and scene counts from the manifests and the registries. The frame count is
   not one of them and is removed from the page instead.
2. `gen_docs_counts.py` with the table, `--check`/`--write`, the four plants above, and a self-test.
3. The blocks in `GATES.md`, `UI/REFERENCE-CHECKS.md`, `PHASES.md` and `PLAN-MASTER.md`, each number
   replaced in place by a reference to the block. No sentence is deleted: a sentence that exists only to
   carry a number keeps what the number cannot say (which board is excluded, and why).
4. The one-sentence phase statement in the three numbering documents.
5. `PHASES.md`'s board table corrected from the tree.
6. `doc-counts` gate in the fast set; `make tests` and `push.sh` green; review; queue row closed.

The plan review (`docs/PLAN/ITEM-12-PLAN-REVIEW.md`) found five flaws, and starting step 1 found a sixth
that the review could not: the frame count is a property of a run rather than of the tree, so it leaves
the page instead of being derived, four of them in the derivation this
plan rests on - the frame count was not derivable the way the first draft said, the gate had a hidden
order dependency, the prose step would have deleted arguments, and the `applayer` number was left out.
The plan above is the amended one.

## Cost to reverse

Cheap, and that is deliberate. A block is a table between markers; removing the mechanism is deleting
the markers and the gate, and every page reads as it does today. The one part that is not free is
decision 2: a reader who has been told the phase number is a roadmap statement will notice if it moves
back to being a status claim, which is the point.

## What this plan does not do

- It does not rewrite `DECISIONS.md` or any record.
- It does not renumber the queue or the four-phase document.
- It does not make `make tests` print anything new; it derives from what the tree holds.
