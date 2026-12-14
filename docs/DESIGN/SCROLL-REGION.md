# The scroll region: one region, one proof

Written before the change, so the next person does not build a third region.

## What already exists

**The sheet body.** `screen_home.c` `hb_sheet_page_begin()` (lines 644-700) draws the page, the
head, and a body that is a real scroll region: `LV_OBJ_FLAG_SCROLLABLE`, `LV_DIR_VER`,
`LV_SCROLLBAR_MODE_AUTO` with a 4 px bar, and a height rounded down to whole rows so no row is cut
by its bottom edge. Two pages use it today, and only two:

* the launcher (`screen_home.c`),
* Settings (`screen_settings.c`).

The comment at the body's creation records the defect it closed: clearing `LV_OBJ_FLAG_SCROLLABLE`
there left a page 330 px taller than its box with no bar and no way to reach the rest of it.

**The app body.** `hb_apps_ui.c` `hb_app_body_h()` / `hb_app_body_fit()` / `hb_app_measure_overflow()`
build the other page family's body and instrument it: `track_body()` names the body for the harness,
`hb_app_measure_overflow()` records how many pixels sit below the fold and which surface cut them
(`"body-scroll"`, `"body"`, `"none"`), the rows drawn against the rows there are, and hands the body
the focus so a press scrolls it.

**The driven probe.** `main_render.c` reads `hb_app_scroll_px()`, `hb_app_body_last()` and
`hb_app_hidden_px()` before and after a drive and prints
`drive|...|before=|after=|scrolled=|bodyh=|seq=`. Q614's HANDOFF fixture - three rows in a body two
rows high - is the frame that proves the handoff: one press takes the body to its end, the next has
nowhere to go and steps the ring.

## The gap

The sheet body is not tracked and not measured. A sheet page's frame record says nothing about what
is below its fold, and no driven line can prove the rest of it is reachable. The five app pages that
came with the branch (`wifi`, `ble`, `nfc`, `subghz`, `terminal`) bypass the sheet body altogether:
each draws its own head and footer and puts its rows in a box of its own with its own row count.
That is why one panel drops rows and another clips them.

## The change

1. `hb_sheet_page_foot()` calls `hb_app_measure_overflow(pg->body)`. One call. The sheet body joins
   the instrument the app bodies already use, so the probe and the frame record cover both page
   families with no second region and no second probe.
2. Pages that draw a list in a box of their own move their rows into `pg->body`. The row count is
   then the region's business, not the page's.

## The rules that come with it

* **A region that hides content must be able to reach it.** The body scrolls, and the last row comes
  into view on a turn. A frame with hidden pixels and no driven proof fails.
* **Every count and every list carries its provenance:** the action or the time that produced it. A
  refused action has produced nothing, so the page shows no count at all, or shows the previous
  table with when it was filled and says plainly that this attempt did not run. A refusal replaces
  the count; it never sits beside it. This is a rule for the template, not a fix for one page.
* **A panel that cannot show the pinned banner plus at least one content row is a chrome defect on
  that panel**, and it is named, not absorbed by bending the page.

## The checks

* `check_scroll.py`: a frame record for a page with hidden pixels must carry a driven line that ends
  with the body at its end and the last row's box inside the body's box. Negative control: clearing
  the sheet body's `LV_OBJ_FLAG_SCROLLABLE` makes the check fail naming the page and the panel;
  restoring it makes the check pass.
* The refusal check: a page whose log carries a refusal must draw that refusal. This turns the
  renderer's human rule ("a frame that logs is a frame hiding something") into a gate line.
* The created-object check: every object a page creates is in the record the layout rules read, so a
  second unstyled object stacked over a page (the terminal's white box) cannot pass unseen.

## What the sweep cannot see, and why it stayed green

The sweep drives one press from a fresh page every time, so it never crosses a rebuild. A page that
rebuilds while it is being turned and loses its body is invisible to the sweep by construction: each
frame it makes starts from a page that has just been built, and that page has a body. This is not a
mistake in the sweep; it is a different instrument for a different question. The driven probe is the
one that crosses a rebuild, and it is the one that found the cardputer settings page walking twenty
rows to y=297 on a 135 px panel with a body pointer of NULL at the end of the drive - the "bodyh=2"
in that line was the probe's fallback for a body that no longer existed, not a body 2 px tall.

Two measured facts from that run, on cardputer: the settings sheet body is 28 px in a page 121 px
tall (the head and the footer have the rest - a chrome defect on that panel by the floor below), and
the body the probe was given at the end of the drive no longer existed.

## One page, one body: the rebuild

A rebuild must keep the body and clean its rows, not delete the body. Deleting it was also what
guaranteed no stale row survived, so the clean has to be provably complete and the rebuild carries
two assertions, not one:

* the scroll position survived the rebuild, and
* the body's row count equals the model's row count after it.

A rebuild that keeps the body and leaves one orphan row is worse than the delete, because it looks
right and drifts.

The driven proof asks it from the other side: drive past a rebuild, come back, and the position is
where it was - not merely that the last row is reachable from the top.

Where the defect lives today: the position is read from and restored to the page object
(hb_ui.c:2167 and 2173-2176), while the rows live in the sheet body, which hb_sheet_page_begin
ignores its parent to create and deletes at the top of every build (screen_home.c:652-655). That
delete is the one that cleared the tracked body on cardputer and left the probe reporting on a body
that no longer existed.

## What is not in this document

No second scroll region, no second probe, no per-page row arithmetic. A page that needs its own head
is a finding, not a workaround.

## The seal is mechanical, not remembered (Q849)

The seal slipped twice in one night: a regeneration chain that stopped at its first script, followed
by a commit of a seal that had not been regenerated. The answer is not a remembered order.

Shape to build: one seal script regenerates all three files (register, verdicts, manifest) and exits
non-zero if any of them fails; and a check refuses a commit whose seal files are not what a fresh
regeneration produces. Then a commit that is not a seal cannot be made by anyone, tired or not.

Proven the same way as everything else: a plant that edits a row without regenerating is refused by
the check, and a regeneration that fails in its second script exits non-zero rather than leaving the
first two written.
