# Item 12 study - one plan, one numbering

Read at `2a82eda`, before any plan. The row says the planning documents disagree with the tree and with
each other. This study lists what disagrees, at HEAD, and asks the question the row's title really
poses: which document is the plan, and which numbers are statements about now rather than records of
then.

## The inventory, verified at HEAD

Each line is a document, the claim it makes, and what the tree says.

| where | the document says | the tree at `2a82eda` |
| --- | --- | --- |
| `docs/GATES.md:23` | `tests: 17 of 17 suites ran, 0 failed, 0 skipped` as the expected output of `make tests` | `tests: suites 62 of 62 ran, 0 failed, 0 skipped`, and `gates 42 of 42 ok` |
| `docs/UI/REFERENCE-CHECKS.md:17` | "the sweep is green at 128 frames with no exclusions" | `sweep: 275 frames, 0 failed (skipped: safe-s3 - no panel size in the manifest)`, so the "no exclusions" half is also wrong |
| `docs/PHASES.md:15` | input drivers "not written" | `hb_input_indev.c` exists and the queue says the drivers are written; the board table repeats "encoder, not written" and "trackball + I2C keyboard, not written" |
| `docs/PLAN-MASTER.md:24` | phases numbered 0 to 5, with Phase 0 as board bring-up and Phase 5 as release | the queue is ordered by band, and the four-phase queue it replaced is kept at `docs/PLAN/QUEUE-FOUR-PHASES.md`; `docs/PLAN/QUEUE.md:21` says so |

Two more that the row does not name, found while looking:

- `docs/GATES.md:24` quotes `applayer: 5 cases, 22 checks, 0 failed` for a target whose numbers are not
  re-derived anywhere.
- `docs/DECISIONS.md` is full of numbers of the same shape ("222 frames, 0 failed", "17 of 17") - and
  every one of them is **correct as a record of the day it was written**. They are not drift.

## The distinction the row is really about

There are two kinds of document here, and the row treats them as one:

- **Live status.** A page that a person reads to learn what the tree does *now*: `GATES.md` (what each
  check prints), `UI/REFERENCE-CHECKS.md` (what the sweep is green at), `PHASES.md` (what exists),
  `PLAN-MASTER.md` (the plan). A number here that the tree no longer produces is a wrong status page,
  and the row's late cost - "he keeps reading a status page that is wrong in our favour" - is exactly
  this class.
- **Record.** `DECISIONS.md`, closed queue rows, commit messages, review documents. Numbers here are
  claims about the day they were written. Rewriting them to match HEAD would destroy the record, and a
  checker that "fixed" them would be worse than the drift.

So the row is not "make every number match". It is: **live-status pages must be derived, records must
be left alone, and the difference has to be a property of the file rather than a judgement each time.**

## What the tree already has, and how far it reaches

`host/tests/gen_counts.py` writes and checks the queue's header count from the queue's own `State:`
lines, and refuses a header that disagrees. Its own docstring records why: a hand-written header said
"the rest of the register was closed" in a tree with 91 open rows. The mechanism exists and is proven;
it covers one page.

`docs/PLAN/QUEUE.md:853` ("How this queue stays true") already carries the rule for the queue: the base
line moves with the tree, and the register wins when they disagree. Nothing extends it to the other
pages.

## The numbering question

Three documents number the work and they do not agree:

- `PLAN-MASTER.md`: Phase 0 (board bring-up) through Phase 5 (release).
- `QUEUE-FOUR-PHASES.md`: four phases, phase 1 closed, phase 2 delivered the audit.
- `QUEUE.md`: bands, ordered, with no phase numbers.

The question a plan must answer is not which numbering is nicer. It is **what a phase number is for**.
If it is a statement about where the product stands, there has to be one, and the others have to point
at it. If it is an artefact of how a document was organised, then the queue's bands are the live
ordering and `PLAN-MASTER.md`'s phases are the product's own roadmap, which has not moved while the
queue did - and the page has to say that in one sentence instead of implying it is the same axis.

## Questions a plan has to settle

1. **Which pages are live status?** A list, in one file, with the numbers each one quotes. A page not on
   the list is a record and is never rewritten.
2. **Who derives each number?** `make tests` prints the suite and gate counts; the sweep prints its own
   frame count; the enum holds the effect count. Each of those is a command that already exists, so the
   checker can run the command rather than count source. That is the same move `gen_counts.py` made.
3. **What happens when a number cannot be derived?** `GATES.md`'s `applayer: 5 cases, 22 checks` comes
   from a target that prints it, so it can be captured. If some page quotes a number no command prints,
   the plan either adds the print or removes the number from the page.
4. **What is the phase story?** One sentence per document saying which numbering it uses and where the
   live one is, and `PHASES.md`'s status table corrected from the tree rather than from memory.

## Next step

Answer 1 and 4 first: they are decisions, and they fix the scope of the checker. Then the checker, then
`PHASES.md`'s table, then the review. Nothing here needs hardware and nothing here changes the product's
behaviour, which is why the row is a half-day and why it should not be done in a hurry between two
defect rows.
