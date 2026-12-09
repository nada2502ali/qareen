# Item 12 plan review - reading the plan against what it will have to derive

Against `docs/PLAN/ITEM-12-PLAN.md`. Five flaws, four of them in the derivation the whole plan rests on.
Each is written with the fix it takes.

## 1. The frame count is not derivable the way the plan says

The plan says the frame count comes from the renderer's tables multiplied by the board list, "which is
exactly what `sweep.sh` counts before it renders". That last clause is false. The sweep skips a board
whose manifest declares no panel size (`sweep.sh:91-95`, which is why the report line carries
`skipped: safe-s3`), and it renders frames beyond `scenes` and `apps`: the Wi-Fi list behind its
fixture, the lock sets, and the focus frames. At `b577f91` the sweep prints 275 frames over five boards,
which is 55 per board, and 55 is not `scenes + apps`.

**Fix:** one derivation, used twice. A small script (`host/render/frame_count.py`) computes the number
from the same three things the sweep uses - the renderer's `scenes` and `apps` tables, the per-app
fixture frames the sweep names, and the manifests' panel-size rule - and:
- `sweep.sh` asserts its rendered count equals it (a board that stops rendering a frame fails there,
  not silently in a doc), and
- the doc block quotes the same number.

If the two ever disagree, the sweep is the one that fails. A doc that quietly agrees with a broken sweep
would be worse than a doc that is stale.

## 2. The gate's order is a hidden dependency

`doc-counts` in the fast set needs `./render` to answer `apps` and `scenes`. The `render` gate builds
the binary, so `doc-counts` passes only when it runs after `render`; in a set whose order is the order
of a make variable, that is a trap waiting for the first person who reorders the list.

**Fix:** `doc-counts` does not run the binary. `frame_count.py` reads the tables from the source
(`main_render.c`'s `SCENES[]` and the app registry) the same way `check_effects.py` reads the enum, so
the gate has no dependency on another gate. The sweep still asserts its own count against the same
script, which is where the binary is available.

## 3. "Reduced to the sentence that points at the block" is where content gets lost

Step 2 rewrites prose in four pages. A page like `REFERENCE-CHECKS.md` is 17 lines of argument with
numbers inside it; deleting the sentences to remove the numbers would delete the argument, and the row
is about status being right, not about pages getting shorter.

**Fix:** the number is replaced by a reference to the block, in place, sentence by sentence. No sentence
is deleted. Where a sentence exists only to carry a number ("the sweep is green at 128 frames with no
exclusions"), it is rewritten to say what the block says plus what the number cannot: "the sweep is
green at the frame count in the table above, with the exclusions named there" - the exclusion
(`safe-s3`) being the half of that sentence that was wrong and that no count can carry.

## 4. The `applayer` number is left out of the block for no reason

`GATES.md:24` quotes `applayer: 5 cases, 22 checks, 0 failed`, and the plan's table does not cover it.
Either the mechanism covers per-target numbers or the page keeps a number that will drift next.

**Fix:** the block has a row per target whose summary line a person reads, and `applayer` is one of
them; the number comes from `check_applayer.py`'s own case and check tables, read as data, not by
running the target. If a target's numbers cannot be read as data, that target's row leaves the block and
its prose number leaves the page.

## 5. The refusal in plant 4 is weaker than it looks

"Point the block at a page not on the live-status list → the checker refuses the row." That only holds if
the checker's table is the only way a block is recognised. If the checker scans for markers anywhere and
then checks the page is on the list, a marker added to `DECISIONS.md` is caught - good. But if a person
adds both a marker and a table row, the checker is satisfied and a record page becomes a live-status
page with a derived number in it.

**Fix:** the table is the authority, and a page not in the table with a marker is a failure in both
directions: the checker refuses an unknown page with markers, and refuses a table row whose page has no
markers. A record cannot become live status by editing one file.

## 6. Found after the review, while starting step 1: the frame count is not a property of the tree

The review's fix for flaw 1 was one derivation used twice. Starting it measured the thing: `./render
scenes` answers 24 and `./render apps` answers 16, and a full sweep writes 48 frames for its last board
while printing 275 over five boards - 55 apiece. So the per-board count depends on what each board's
fixtures render, which is a fact about a run, not about the source. No derivation that reads the tree
reproduces it, and a page quoting it will drift by design.

**Fix, and it is the plan's own rule:** the frame count leaves the page. "The sweep is green on every
board the manifests declare, excluding any board with no panel size" is true, checkable from the
manifests, and cannot go stale. What a reader loses is a number; what he stops reading is a number that
was wrong in his favour.

## What survives the review

- Decision 1 (a closed list of live-status pages) and decision 2 (one live ordering, one roadmap, one
  record, each with a sentence saying which question it answers).
- The mechanism's shape: generated blocks, `--check` in the fast set, `--write` never in a gate.
- The rule that a number no derivation can reach leaves the page.
- The four plants, with 4 amended and 1's plant restated against `frame_count.py`.

## Amended steps

1. `frame_count.py`: the derivation, reading the tables from source, with the panel-size rule and the
   fixture frames; `sweep.sh` asserts its count against it.
2. `gen_docs_counts.py` with the table, `--check`/`--write`, the self-test and the four plants.
3. Blocks in the four pages, prose numbers replaced in place by a reference, no sentence deleted.
4. The phase sentence in the three numbering documents; `PHASES.md`'s board table corrected from the tree.
5. `doc-counts` gate in the fast set; `make tests` and `push.sh` green; review; queue row closed.
