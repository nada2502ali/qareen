# Item 10 review - one Back, always visible, always the same

The row: GUI pattern 6 of the reference, "a Back control that is always visible and always in the same
place". What shipped, what the instrument cost, and what the instrument got wrong on the way.

## The decision the row turned on

The reference's sentence has a placement clause in it ("the last cell of the action bar"). Read as a
placement rule it costs a body row on every 170 px frame, because the action bar's measured height is
what the body is sized from. Read as a clarity rule - one control, one place, no explanation needed -
the tree already satisfied it: `hb_ui_header()` draws a back control in row one, top left, on every
page that has a header.

The row is a clarity rule, and the amendment is in `docs/UI/REFERENCE-CHECKS.md`. The plan
(`docs/PLAN/ITEM-10-PLAN.md`) says it is superseded on that question.

## What the panels actually needed

Four of the five panels have a header band, so the header's control is the answer there. The fifth
(240x135 Cardputer) has no header band at all: `header_variant()` returns `HDR_NONE` below 200 px, so
`hb_ui_header()` still builds its rows but the band is zero height and the control inside it is not on
the glass. On that panel there was no back control on any page, and `hb_ui_back()` has one caller -
the control's own callback - so the only way off an app page there was Home.

The placement chosen for that panel: the status row's left end. The status row is the only chrome
every page of that panel carries, so it is the only place a control can be on every page; the corner
is the same corner the header uses; and the cost is twelve pixels of a 240 px row rather than a
content line on a 135 px panel. It is paid out of the row's 14 px left pad, not out of the items in
the row: paid out of the right cluster, the chevron shed the battery percentage and the storage tag to
say "back", which is the wrong fact to keep.

The one place a control is built is `hb_ui_back_control(parent, size, where)` in `hb_ui.c`. The
container is chosen by panel; the control, its callback and what the record says about it are the
same. Two build sites: the header's row one (`"header"`) and the status row's left cluster
(`"status"`).

## The instrument, and the two corrections it needed

The record carries `back:{count,where}`. `count` is how many back controls are visible on the frame.

1. **A count taken at build time described the wrong thing.** The first version incremented a counter
   in the builder, so it reported the control that had been created, not the control on the glass: on
   the launcher, where the whole app page is hidden, it reported one. It now asks
   `lv_obj_is_visible()`, which walks the ancestors, and the launcher reports zero.
2. **One stored pointer answered for the last control built.** With a single `s_hdr_back_obj`, the
   header's own (invisible) control was built after the status row's on the 135 px panel and answered
   zero for a frame that had a visible control. The count is now a walk of the screen that is up,
   over objects that mark themselves with `LV_OBJ_FLAG_USER_2`. `USER_1` was the first choice and it
   collided with the status bar's right cluster, which is marked with it: the walk counted a cluster
   and reported the place as `"right"`.

`host/render/check_back.py` asserts: every frame the harness built inside an application
(`"shell":"app"`) has exactly one visible back control, and every such frame on a board reports the
same place. Frames of the launcher, the boot scenes, the settings page and the capability list are
counted and named, not failed: a page with nowhere to go back to carries no back control. The kind
comes from the harness that built the frame, not from the page name - `hb_ui_current_app()` answers
`"home"` for pages drawn inside an application shell (the refusal pages, the recon page), so a checker
reading the name would have skipped thirteen frames per board that are application frames with a
header.

## Evidence

- `make -s sweep`: **275 frames, 0 failed**, skip: safe-s3 (its manifest declares no panel size).
- `check_back`: **30 application frames with one back control on each of the five boards** - `header`
  on t-deck, t-display-s3, t-embed, t-embed-cc1101; `status` on cardputer - and **18 non-application
  frames** on each board.
- Red first, both directions, on the code as it was before the fix:
  - plant 1, the header draws no control: t-deck, **13 application frames with 0 back controls**,
    `check_back` exits 1.
  - plant 2, the status row draws no control: cardputer, **13 application frames with 0**, exits 1.
- `check_back.py --selftest`: 6 of 6 cases, including a record with no `back` field, an application
  frame with none, an application frame with two, and a launcher frame with none.
- The gate `back` runs that self-test, because `push.sh`'s fast set does not run the sweep: a checker
  whose only caller is the sweep is a checker that does not run.

## Second control removed

`app_mission.c`'s first-use error bar carried a cell labelled `BACK` (callback `trust_no_cb`). It now
reads `NOT NOW`. The page already carries one back control; a second control wearing the same word in
a different place is the ambiguity this row exists to end. No frame in the sweep reaches that state,
so this is a label change verified by reading the call site and by the suite, not by a frame.

## False starts, recorded

- The strip back control in `hb_appbox.c` (12 px, first in the row, title measured around it). It was
  built, rendered, and looked right on the 135 px Wi-Fi page - and it covered only the two apps that
  build an app box. The other eleven application frames on that board had no control. Removed rather
  than kept beside the status row's, because two places on one panel is the thing the row forbids.
- A header band on the 135 px panel: correct, visible, and it costs a content line on the panel with
  the least height. Not taken.
- `LV_OBJ_FLAG_USER_1` as the control's marker: collided with the status bar's right cluster.
