# Item 10, plan: one Back, added where no page can forget it

**Superseded on the placement question, and kept for the rest.** The reading below was to move Back to the
bar's last cell. Read against what the rule is for, that is the wrong trade: the reference's clause is a
placement clause, the document's own framing of it is a clarity rule, and the tree already satisfies the
clarity rule with the header's back button. The cost of the placement clause is a body row on the 170 px
panels, which item 8 had just closed as the panel with the least room. `docs/UI/REFERENCE-CHECKS.md` carries
the amendment and the reasoning; what survives from this plan is the deletion of the second control, the
rename of mission's refusal cell, and the assertion built on the bar's cells.

The original reading, for the record: move Back to the bar's last cell, in the one place that makes it
unforgettable rather than in thirteen app files.

## The change

1. **`hb_app_bar()` appends the Back cell itself**, last, wired to `hb_ui_back()` (`hb_apps_ui.c` already includes
   `hb_ui.h`). A page that builds a bar gets Back without asking, and a page added later cannot forget it. This is
   the same argument the fixture tag makes for living in the status bar: an element every page must carry belongs
   to the chrome, not to thirteen views.
2. **The header's back button and `back_cb` are deleted** (`hb_ui.c:1426`, `:1460`). Deleting rather than keeping
   both is the dead-guard rule applied to a widget: two back controls is one back control and one thing that will
   drift.
3. **`app_mission.c:392` stops calling a refusal "BACK".** That cell is `trust_no_cb` on the first-use card, a
   refusal and not a way back. With the bar's own Back in place the same word would mean two things in the same
   row, which is exactly what pattern 6 exists to prevent. It becomes `NOT NOW`.

## The layout consequence, measured before the change

The bar wraps (`LV_FLEX_FLOW_ROW_WRAP`) and the body is sized from the bar's measured height (D93, D96), so a
fifth cell can cost a body row on the narrowest panels. The record already reports the bar's cells, so the
before-and-after is mechanical: `bar` and `rows.drawn` per frame, per board, at this commit and at the commit
that lands the cell. The plan's acceptance is that no page loses a drawn row on the four boards the sweep
renders; if one does, that page's row set is the conversation, not the cell's presence.

## The assertion

`check_bar.py` grows one rule once the behaviour exists: every frame with a non-empty `bar` has `BACK` as its
last cell. A frame with no bar is counted and named rather than failed, the same treatment the sweep gives a
board it cannot render. A second, cheaper check goes with it: no source outside `hb_apps_ui.c` builds a back
button, which is what makes the deletion in step 2 stay deleted.

## Red first, three plants

1. A bar built without the Back cell: `the last cell is not BACK`, from `check_bar.py`.
2. Back appended but not last: the same rule fires, which is why the rule reads the last cell and not the list.
3. The header's back button restored: the source check that no other file builds a back button fires.

## What the critical review must attack

- Whether `hb_ui_back()` is safe on every page that has a bar. On an app page it closes the app; the plan assumes
  it is a no-op or a page pop elsewhere, and that assumption has to be read in `hb_ui.c` rather than trusted.
- The terminal's bar, which builds small buttons instead of page-sized ones, and whether the extra cell wraps it.
- `hb_app_bar()` is called before the app adds its cells, so the Back cell is created first in child order unless it
  is appended last. The plan says appended last; the review must confirm the order the record reports is the order a
  person sees, since a wrapping bar's visual order is the child order.
- Whether deleting the header's button leaves `hb_ui_header()` with an unused parameter or an unreachable branch.

Nothing in `src/` before the review.
