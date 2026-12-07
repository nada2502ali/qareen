# The GUI/UX reference, turned into checks

Source: `48-gui-ux-reference-d97ebca6.md` (the revised reference; the earlier `f9ea22f3` copy
is superseded). This document is the working map for phase 2: every pattern the reference
says to copy, the screen it lands on, and the check that proves it, marked with whether
that check exists today.

The rule the reference sets is that the check is the deliverable, not the prose. So a row
below is not done until its check fails when the tree violates it.

## What already exists

`docs/LAYOUT.md` section 5 holds seventeen assertions the harness enforces on every frame:
A1 to A10 read the layout report, P1 and P2 read the pixels, T1 to T5 cover text that is
cut, past an edge, or drawn in a face with no glyph for it, and T6 is the snapping rule
(D93) that a page ends on a whole row or a whole line. `make layout`, `make sweep` and
`make tests` run them, and the sweep is green at 128 frames with no exclusions.

## The ten to copy, and the check for each

| # | Pattern | Lands on | Check | State |
|---|---|---|---|---|
| 1 | Output promoted to a full screen | Console, Logs, capability WHY | a frame of the full-screen view exists for each of those three, and its text region is taller than the page's by at least one whole line | to build |
| 2 | Frame-based pagination on tiny screens | Console and Logs at 135 | a frame with more output than fits carries `n/m` in the header, and m matches the frame count the renderer computes | to build |
| 3 | Repeat and acceleration on a long list | Wi-Fi Lab, BLE Lab, Files, Capabilities | a host test on the input layer: one detent moves exactly one row, and past the threshold a held direction repeats; the held-key variant stays out until a five-way exists | to build |
| 4 | Marquee only on the selected row | the same lists | at most one label in a frame is in marquee state, and it is the selected row's | to build (needs the report to carry a marquee flag) |
| 5 | Disabled entries are skipped | Capabilities, Settings | a frame with a refused row shows the row, and a cursor walk over the list never lands on it (host test over the list model, plus the frame) | to build |
| 6 | One Back, always visible, always the same | action bar, every screen | every frame whose page has an action bar has a cell labelled BACK, and it is the last cell | **blocked, see below** |
| 7 | Loading as a named state with progress and cancel | every scan | a frame per scanning page showing elapsed time, and the cancel action returns to the list | to build |
| 8 | Empty state as a sentence | Wi-Fi Lab, BLE Lab, Files, Sensors | a frame per such page in its empty state, and the state text is a sentence with an action, not a zero count | to build |
| 9 | One-screen first run | first-run, cardputer and t-deck | deferred: needs the keyboard path on those boards, which now exists, so this becomes checkable | deferred |
| 10 | Boot gate with a timeout | boot | a frame of the boot gate with the trust state and a visible countdown, on the boards that have a display | to build |

## The seven not to copy, as rules the harness can enforce

| # | Anti-pattern | What a check can assert |
|---|---|---|
| 1 | A back control that has to be explained | covered by pattern 6's check: one label, one place, every screen |
| 2 | Modes that swallow the menu | every page has a route to the launcher: a host test over the page stack, not a frame |
| 3 | A 16-item top level | the launcher's tile count per board is a number in the report; a check fails when it needs scrolling at 135 |
| 4 | Long press as the only route to options | every option reachable by a press; asserted in the button map test, not a frame |
| 5 | Apps drawing their own chrome | already structural: `hb_ui_open_app` builds the page and the views build only the body. A grep-level check that no app file calls the chrome builders |
| 6 | Touch targets at the panel edge | the action bar's inset is a number in the report; a check fails when a cell touches the frame edge |
| 7 | Colour that needs the manual | every state that is coloured also carries its word in text; a check that each state label's text is non-empty |

## The one thing that blocks pattern 6 today

The rule from the reference's section 13 is "a screen where Back is not the last cell is not
done". Measured today, that check cannot be written against what the harness reports: of
the 32 scene reports the sweep writes, none contains a text cell labelled `BACK` at all, so
either the action bar's Back is drawn as an icon, or it is a route the UI provides without
a labelled cell.

Two ways to settle it, and the choice belongs with the code that draws the bar:

- have the report carry the action bar's cells with their labels and their order, then
  assert the last one is Back; or
- assert it in code, where the bar is built, and keep the frame check for the case where
  the bar is absent when it should be present.

Until one of those is chosen, pattern 6 is not done, and the reference's own completion rule
says so.

## Order of work

1. Pattern 6's report field, because it is the reference's completion gate for every screen.
2. Patterns 1, 2, 7 and 8, which are one behaviour each on screens that already exist.
3. Patterns 3, 4 and 5, which need the list model to expose selection and refusal to a host
   test rather than only to a frame.
4. Pattern 10, then pattern 9 last, because it is the only one that needs a first-run flow
   rather than a change to an existing screen.
