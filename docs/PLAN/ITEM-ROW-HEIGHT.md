# The row that is one pixel shorter than the line it holds

## What was queued

The note carried from the bar work said the 240x135 option list measured 16 px where its label's line box was 17,
and that the fix belongs in `hb_app_row_h()`'s arithmetic and the body's flex rounding rather than in a style.

## What the frames say, measured at 044ea8d

Every frame on all five boards, asking one question of the record: does any label sit in a parent box shorter than
its own line box?

| board | labels short | box | line box |
|---|---|---|---|
| 240x135 | 1 | [8, 40, 231, 57] = 17 px | 18 |
| 320x240 | 1 | [8, 40, 311, 57] = 17 px | 18 |
| three 160 px boards | 1 each | [8, 40, 161, 57] = 17 px | 18 |

All five are the same label on the same page: `08-capabilities`, the panel title. Its drawn extent is rows 40 to 57
inclusive, which is 18, so it does not merely sit in a 17 px box - it draws one row past it. The container the
earlier note named is not this one: on 240x135 it now measures 16 px and its label's line box is 15, which fits.

So the defect is real, it is one label on every board, and it is in the height the title's row is given, not in the
font and not in a style. That the earlier note pointed at a different container is worth keeping: the note was
right that a row is sized from a number that is not its line box, and wrong about which row.

## What has to change

- Find the object that gives the `08-capabilities` title its 17 px. `hb_app_panel()` builds its title with
  `f_xs`, whose line box is 15, so this page's title comes from somewhere else and that has to be found before
  anything is edited.
- The fix is the height arithmetic, not the style: a row that holds a line is at least that line's box, and the
  body's flex rounding must not take the last pixel back.
- Then the whole five-panel sweep, because a row that grows by one pixel is a row that can push a body over.

## How it is proved

Red first: a check that walks the record of every frame and fails when any label's parent box is shorter than its
line box, run against 044ea8d, naming the five frames above. Quiet after: the same check over the same 275 frames.
The check belongs in the sweep beside the others, and an empty set of frames is a failure with its own sentence.
