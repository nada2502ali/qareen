# Item 10, study: one Back, and the tree already has one in the wrong place

Measured at `aea9407`. The reference's pattern 6 is its completion gate for every screen: "a screen
where Back is not the last cell is not done". `docs/UI/REFERENCE-CHECKS.md` already studied it and
concluded the behaviour has to be built before the check can be written. This study adds the one fact
that changes the shape of the work.

## The inventory

- **Fourteen files call `hb_app_bar()`** (thirteen app views plus the header's own declaration). The
  bar is a wrapping row of buttons and each app adds its own cells: `SCAN`, `STOP`, `REFRESH`, and so on.
- **No app adds a `BACK` cell.** The queue's premise is right about the bar.
- **But the app header already builds a back control.** `hb_ui_header()` (`components/qareen/src/ui/hb_ui.c:1431`)
  puts a back button in row one with `back_cb` wired to `hb_ui_back()` at `:1460`, and its own comment says
  "row one is the way back and the name". So Back is not missing from the product; it is in the header, top
  left, drawn by the chrome every page shares.
- **The physical keys are separate and stay.** `HB_KEY_BACK` is mapped in `hb_hal_input.c` from the encoder
  press, the trackball's Esc and the keyboard's backspace, and the reader has its own mapping in
  `hb_reader.c:22`. None of that changes with a cell.

## What that means for the rule

The reference asks for one Back, last cell of the action bar, every screen. The tree has one Back, first
item of the header, every screen. Both are "always visible, always the same"; they differ in place and in
which container owns them. Two placements cannot both stand: the anti-pattern list's first entry is "a back
control that has to be explained", and a person who finds Back in the header on the launcher and in the bar
inside an app has two rules to learn.

So this row is a placement decision, not a missing control, and the study can state the two answers:

**(i) Move Back to the bar's last cell.** The header keeps the title and the chip; every app's bar ends with
a Back cell. Cost: the bar wraps, so a `BACK` cell adds a cell to a row that already sheds on the 170 px
boards; the body is sized from the bar's measured height (D93, D96), so every page's body shrinks on the
narrowest panels. The header's back button and its callback are deleted rather than duplicated, which is the
dead-guard rule applied to a widget.

**(ii) Keep Back in the header and amend the rule.** The header is the one surface every page carries and it
is drawn before the body, so Back is already where a person looks first. Cost: the rule stops being the
reference's rule, and the row becomes a documented deviation rather than a change. That is a decision for the
owner of the reference, not for the tree.

My reading, offered as one: (i). The reference's rule exists so that a person does not have to learn where
Back lives per screen, and the header/bar split is exactly that. The cost is real but measured: it is one
cell in a wrapping bar, and the row's own text already says every other screen pattern should be measured
after this one rather than before.

## What the check would assert, once the placement is settled

Two parts, both mechanical and both in the record rather than in a reader's eye:

1. The bar's cells are reported with their labels and their order, per frame, so the last label is readable
   from the frame record.
2. Every frame whose page has an action bar has `BACK` as its last cell. A page with no bar is not a failure;
   it is counted and named, which is the same treatment the sweep gives a board it cannot render.

Part 1 is the missing instrument: the record carries the bar's height in `budget.actions` but not its cells.
That is the first code step whichever answer wins, and it is useful on its own.

## Order

1. The bar's cells in the record (labels and order). Red first: a page with no `BACK` last cell fails once the
   cell is expected.
2. The placement change, if (i) is taken: delete the header's back button, add the bar's last cell, and let the
   bar's measured height flow into the body as D93 and D96 already do.
3. The sweep's check, per board, with the 170 px panels watched for a body that loses a row to the extra cell.

Nothing in `src/` before the plan and its review.
