# The row-height item: measured, and it is not a defect

## What was queued

The note carried from the bar work said the 240x135 option list measured 16 px where its label's line box was 17,
and that the fix belongs in `hb_app_row_h()`'s arithmetic and the body's flex rounding rather than in a style.

## What the frames say, at 6c20b61

Every frame on all five boards, asking one question of the record: is any label in a parent box shorter than its
own line box? One label on each board came back short - the capabilities title, `[8, 40, 231, 57]`, against a line
box of 18 - which is five frames and looks like a defect of exactly the shape the note described.

It is not. LVGL's coordinates are inclusive: a box from `py1` to `py2` is `py2 - py1 + 1` pixels tall, and that box
is 18. The line box is 18. The label fills its row exactly.

The arithmetic was checked against the layout rather than argued: setting that row's height to 22 in a throwaway
build moved the box to `[8, 40, 231, 61]`, which is 22 rows - so `py2 - py1 + 1` is the height, and the 17 the
first pass computed was the subtraction that forgot the last row. The queued note's own numbers, read the same way,
are 17 and 17: the option list it named was never a pixel short either.

## What this leaves

- Nothing to change in `hb_app_row_h()` or in the body's flex rounding. The row-height item closes as a
  measurement error, not as work, and the sweep needs no change for it.
- A `check_rowheight.py` was written to guard the property and then thrown away: with the off-by-one corrected it
  reports zero on all five boards, and there is no earlier tree to prove it red on. A check that cannot be shown to
  fail is not a check, and it would have been the third instrument tonight whose first version was wrong about the
  thing it was measuring.
- The lesson worth keeping: `py2 - py1` is not a height in this record. Anything that reads a box out of the
  layout record has to add the row it forgot.
