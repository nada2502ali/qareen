# Q397 - the app body measures a scroll that never happens

**Where:** `components/qareen/src/apps/hb_apps_ui.c`, `s_scroll_px` (line 237) and the body sizing at
line 410, plus the frame record that prints it (`main_render.c:406`).
**Status when this plan was written:** open, and now blocking the honest verification of other rows -
item 11f's row is drawn and laid out and cannot be framed because it sits below the fold.

## What the code does

The app body is sized to the rows that fit: `lv_obj_set_height(body, sum)` at the end of the layout
function, where `sum` is the height of the children up to the first one that does not fit. The rows
after that point are not hidden, not clipped, and not scrolled - the body is simply shorter than they
are, so nothing draws them and nothing can reach them.

`s_scroll_px` is computed one statement earlier:

    s_scroll_px = (fit < vis && total > limit) ? (int)(total - limit) : 0;

and its own comment says it "is a number the frame record carries and the sweep prints ... and
nothing is drawn on the glass for it". So the tree measures how far a page would scroll, records the
number, prints it in the frame record, and never scrolls. A person holding the device cannot reach
the rows the number is about, and a frame cannot show them either.

That is the same defect class as the rest of this queue, one layer up: a value that looks like a
capability, is measured and reported, and has no path a person can walk.

## Why it is not a small fix

Three separate things are tangled in the same function:

1. **The body is sized to its content, not to its region.** `lv_obj_set_height(body, sum)` makes the
   body shorter than the panel, which is what makes the panel read as "a box with room in it". The
   moment the body becomes a scroll container it must be the region's height instead, and the
   comment at that line says the shorter box is deliberate.
2. **The row arithmetic exists to avoid slicing a row.** Rows are cut only at whole-row boundaries,
   and the paragraph case snaps to whole line boxes. A scroll container makes the arithmetic
   unnecessary for reachability - but it is still what keeps the *first screen* ending on a row
   rather than through one, so it cannot simply be deleted.
3. **Nothing in the harness can scroll.** The render harness draws one frame at scroll 0. Even with
   a working scroll on the glass, a frame of the lower rows needs a hook that moves the body before
   the frame is written, and `check_frames` needs to record the offset it was drawn at (the layout
   already carries a `scroll` field, which is `hb_app_scroll_px()`, the *measured* number, not the
   *drawn* one - so today the record can say 40 while the frame shows the top).

## The fix

1. The body keeps the region's height and gains `LV_OBJ_FLAG_SCROLLABLE` with `LV_DIR_VER` when its
   content is taller, the same way the page workspace already does it (`hb_ui.c:597`). The rows below
   the fold become reachable by a drag, which is the thing the product promises and does not do.
2. The first screen still ends on a whole row: the snap arithmetic stays, and it decides where the
   first frame's last row ends, not what exists.
3. `s_scroll_px` becomes the *drawn* offset: `lv_obj_get_scroll_y(body)`, read at frame time, so the
   record cannot claim a scroll that did not happen. The measured "how much is hidden" number keeps
   its own name (`s_hidden_px`) and the sweep prints both.
4. The harness gains `HB_SCROLL_PX=<n>`, which scrolls the body to that offset before the frame is
   written, and the layout records the offset actually applied. A frame that claims scroll 0 while
   the body is scrolled would be caught by comparing the two.

## The checks, and what could go wrong

- A frame of the settings page at the offset 11f's row needs, showing the row whole (`v:1` in the
  layout, no `miss`), rendered from the commit it ships in.
- A frame at offset 0 of the same page, unchanged from today, so the fix does not move the top.
- `check_frames` refuses a layout whose recorded offset is not the one the harness was asked for.
- The regression to watch: a scrollable body that is also the flex parent of the rows can change
  row heights on the narrow 170 px boards. The sweep already renders those; both boards get a frame.
- No physical board: a drag cannot be performed here. The frame proves the body *can* be at an
  offset and that the rows are whole there; it does not prove a finger moves it.

## Order of work

1. Split the two numbers (`s_scroll_px` drawn vs hidden) with no behaviour change; suite and frames
   unchanged. This is the piece that makes the record honest even before the scroll works.
2. Make the body a scroll container; render both boards at offset 0 and at 11f's offset; inspect.
3. Harness hook `HB_SCROLL_PX` + the `check_frames` comparison.
4. One commit per step, queue item closed at the end with the frames from the shipping commit.

## What was measured before any of that was built

A harness hook (`HB_SCROLL_PX`) was written, tried and reverted in the same run, and it found the
thing this plan was wrong about.

The hook found the first vertical-scrollable descendant of the active screen, scrolled it by 900 px,
and the layout then reported `page_scroll: 900`. The frame was unchanged: 105 pixels differ between
the scrolled frame and the plain one, and the settings page's own rows did not move - the row this
whole row is blocked on (`Capture check`, laid out at y 918 to 933) stayed below the fold with `v:0`.

So a scroll region in this tree can report an offset while nothing it holds moves on the glass. That
is the same defect one layer deeper than this plan assumed: it is not only that the app body measures
a scroll it never performs, it is that the page workspace's scroll region - the one `hb_ui.c:597`
turns on when a page is taller than the panel - can carry an offset that draws nothing.

The next step is therefore not "make the body scrollable" but "find which object the rows are
children of, and whether the region `hb_ui.c` turns on is their ancestor at all". The hook is not
kept in the tree until it can refuse a frame whose content did not move: a record that says
`page_scroll: 900` over an unchanged picture is worse than no hook.
