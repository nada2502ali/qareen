# Item 12 review - one plan, one numbering

Plan: `docs/PLAN/ITEM-12-PLAN.md`. Study: `docs/PLAN/ITEM-12-STUDY.md`.

## What changed

- `host/tests/gen_docs_counts.py` derives the numbers a live-status page quotes from the tree (the suite and
  gate lists the Makefile holds) and fails when a page disagrees. Gate `doc-counts`, in the fast set. It has no
  mode that rewrites a record. Selftest 5 of 5.
- `docs/GATES.md` quotes the suite count the checker derives. `docs/UI/REFERENCE-CHECKS.md` no longer quotes a
  frame count: that figure is a property of a run (the sweep prints it), and no source derivation reproduces it.
- `docs/PHASES.md`: the input drivers are written (`hb_input_indev.c`, `hb_reader.c`), compile-verified and
  frame-verified on the host, never run on a board. The board table says the same.
- Each of `MASTER.md`, `QUEUE-FOUR-PHASES.md` and `QUEUE.md` carries one sentence saying which question it
  answers: roadmap, replaced record, live ordering. The record is not otherwise edited.

## Both directions

Red: with `docs/GATES.md` changed to "61 of 62" the checker prints "says the suites make tests runs 61, the tree
says 62". Green on the restored file: "1 page(s), every quoted number matches the tree".

## What it does not prove

It covers the one page that quotes a derivable count today (GATES.md). The applayer line (5 cases, 22 checks)
is a figure the target prints when it runs, and is not derived here. A page that begins to quote a number joins
the checker's table with the command that derives it, or it is not live status.
