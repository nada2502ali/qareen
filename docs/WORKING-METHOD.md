# Working method (fixed order)

This order is the rule for every phase of Qareen. Steps are not optional and are not
reordered because code feels close.

1. **Study the reference firmware.** Bruce and ESP32 Marauder, read from source, plus their
   licences before anything is taken.
2. **Understand it.** Write down the architecture, the patterns, and the trade-offs they made,
   in our own words, with file references.
3. **Write the plan.** Scope, architecture, milestones, acceptance tests.
4. **Critically review the plan.** Attack it as a reviewer would: what breaks, what is
   hand-waved, what is untestable.
5. **Fix the flaws the review found.** Decisions recorded with reasons.
6. **Implement.** Only after the plan has survived its own review.

Each step leaves a document in `docs/`:

| Step | Artefact |
|------|----------|
| 1-2 | `docs/REFERENCE-STUDY.md` |
| 3 | `docs/PLAN.md` |
| 4 | `docs/PLAN-REVIEW.md` |
| 5 | `docs/DECISIONS.md` |
| 6 | code, `docs/PHASES.md`, `docs/FLASHING.md` |

A step is not "done" because a document exists. It is done when the next step could be done by
someone else from that document alone.

## Licence discipline

- Bruce is **AGPL-3.0**. Read it, learn from it, do not copy from it. A single lifted function
  would put this whole repository under AGPL and under its network clause.
- ESP32 Marauder is **MIT**. Code may be reused with its copyright notice. We still prefer to
  reimplement on ESP-IDF rather than port Arduino code, and anything genuinely borrowed is
  recorded in `docs/DECISIONS.md` with the file it came from.

## A red proof has to run the binary you patched

`make render` and `make render-crypto` are two builds of the same harness with separate
object directories (`obj/` and `objc/`). A red proof that patches a source and runs
`make render` leaves the case that uses `render-crypto` executing the old object, so the
case passes and the proof reads "0 failed" - a false green from a proof that tested the
previous binary. `make applayer` builds both and builds the token mint tool; a single
`make render` does not. Any case that links crypto carries this trap, and the same shape
applies to any second build of the same sources: when a proof does not fire, check which
binary the case actually ran before concluding the case is weak.
