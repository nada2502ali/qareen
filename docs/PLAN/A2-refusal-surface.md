# A2: the refusal surface

Status: steps 1 to 3 done (register prose, the screen, the scenes); step 4 in
docs/LAYOUT.md section 7 and D91. Group A, item A2 of the master plan.

## What A2 asks for

"A screen a buyer can read, one page per capability with its precondition and its
reason."

The register already holds the facts: 30 claims, each with evidence, confirmation
and decision, and a derived state that cannot be written, only reached. What the
register does not hold is the two sentences a person who is not the engineer needs:
what this capability needs before it will run, and why it is refused or gated when
it is.

## What exists

- `hb_claims.h`: the register. `id`, `text`, decision, evidence, confirmation, the
  named test and board where there is one. Static assertions refuse a claim that
  asks for hardware evidence without naming them.
- `docs/CLAIMS.md`: generated from the register by `./render claims`, and
  `make docs-check` fails if the committed copy differs. A hand edit is a defect.
- The app header carries one derived word in a chip, and the refusal page under it
  says which thing refused the launch. That is a per-app sentence, not a per-claim
  page: an operator can read why Asset Recon will not start, but not why the device
  will never transmit on the sub-GHz band.
- The launcher's header carries the same chip, derived from the register.

## Design

**The register gains two strings per claim**: `needs` (the precondition, in the
operator's words) and `why` (the reason, for a refused or gated class; empty for a
capability that is simply built and unproven). They live in the register rather
than in the screen because the rule in `hb_claims.h` is that a user-visible string
that is not in the register does not ship, and because the generated page then
carries them for free.

**One screen, generated from the register.** `Capabilities`: a list of every claim,
grouped REFUSED first, then GATED, then the rest, each row an id, a name and the
derived state. Selecting a row opens a detail page for that claim:

    C17  DEAUTH
    REFUSED
    EVIDENCE  NONE     CONFIRM  NONE     DECISION  REFUSED
    What it needs: nothing. This is not a capability with a precondition.
    Why: it is a class this product does not build. A frame that
         disconnects someone else's client is an attack on a person who
         did not consent, whatever the token says.

Detail is one builder parameterised by the claim, not 35 screens.

**Where it is reached from.** The launcher's header chip is already the register's
one-word summary; it becomes the way in, and Settings carries a row that opens the
same screen. The dock is not an option: it is built with five items and hidden by
`page_show()` on every page, so it is currently unreachable and adding a sixth item
to something nobody sees would be a lie about the surface.

## What could go wrong, and what the plan does about it

1. **Prose that drifts from the code.** A `needs` line that says "a signed token
   naming this target" beside a gate that does not check it is worse than no page.
   The prose is written against the gate's own table (`hb_gate_effect_claim`) and
   the app's declared permissions, and the review pass for each entry is "read the
   gate, then read the sentence".
2. **Thirty pages of hand-written text.** The text is in the register, once,
   and the generated `CLAIMS.md` shows it beside the axes, so a reviewer sees the
   claim and the sentence together.
3. **The narrow board.** 240x135 with a header and a scrolling list. The page is a
   normal workspace page, so it gets the budget, the snap and the scroll bar
   already built; the sweep adds scenes for it on all four boards.
4. **A page that reads as marketing.** The vocabulary is fixed by the register
   (PROVEN, UNVERIFIED, UNPROVEN, REFUSED) and the detail page prints the two axes
   and the decision rather than the derived word alone, so a reader can see that
   PROVEN is unreachable without a named test and a named board.
5. **A new screen nobody checks.** New scenes in `SCENES[]` so the sweep renders
   the list and one detail page on every board, and `make docs-check` covers the
   generated register page.

## The review pass, and the constraint added to it

Each prose sentence is reviewed against the code behind its row, in this order:
read the path the row names, then read the sentence, then delete the sentence if
the path does not do what it says. One constraint is now part of that pass, and it
is the reason the pass is not a reading exercise:

> A sentence may not name a gate input, a test id or a state that the gate does not
> actually read. If the sentence says "needs a signed token", the gate must read the
> token on that row. If it says "needs a board", a test must name one.

Applied to the register, that rule has three consequences worth stating: a refused
class may not describe a route past itself, because `hb_gate_eval()` returns
REFUSED_REGISTER before it reads a scope or a token; a built claim may not borrow
the token's authority if nothing on its path asks the gate; and no row may name a
board, because no test has ever run on one.

## Steps

1. Register: `needs` and `why` fields, filled for every entry; `CLAIMS.md`
   generation extended; `docs-check` still green.
2. The screen: list and detail, built from the register, reachable from the
   launcher header chip and from Settings.
3. Scenes: `08-capabilities` (the list) and `08-capabilities-refused` (the detail
   for a refused class) in `SCENES[]`, so the sweep covers both.
4. Docs: LAYOUT.md for the two page shapes, DECISIONS.md for the entry point and
   for the register carrying prose.
5. Sweep, tests, build, frames at native size, report.
