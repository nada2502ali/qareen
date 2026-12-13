# Step 0: the page template, and the one rule that holds it off main

**State:** the branch exists on the remote (`ui/sheet-page-template` at `9c0d4624`) and does not merge into main. The
plan's own rule is that it lands when the fold rule is green on every board, and it is not: twelve frames fail one rule,
on three boards.

## What the branch holds

`git diff --stat main...ui/sheet-page-template`: 62 files, 2153 insertions, 805 deletions. The page template itself is in
`host/render/main_render.c` (+617), with `host/render/check_sheet.py` new (+113), the sheet's own `screens.ts` and
`style.css` corrected (+424/+2), `sweep.sh` (+7) and `stubs.c` (+3). Its three commits are Q715's: the body region's
height rounded from its top padding so the last whole row ends on its own edge, one row of headroom so the row that would
end on the fold is never the one it cuts, and the on-row fill and lit check so a switch shows its state once.

## The rule that fails, measured

Reproduced on the branch in this tree at `9c0d4624`: `make -s render`, then `make -s sweep HB_OUT_DIR=...` gives
**315 frames, 12 failed**, and every one of the twelve is the same rule and the same row:

    07-settings: T3: 'NFC reader' visible 6px is not whole 9px lines

Twelve frames: 07-settings, 07-settings-cardfull and 07-settings-nostorage on t-display-s3, t-embed and
t-embed-cc1101, plus lockset-done on t-display-s3. So it is not one board - it is the settings page on the three
boards that are not the widest, and the row that ends on the fold is the NFC reader row, cut at 6 px of a 9 px line.

T3 is the rule that says a visible part of a row is a whole number of line boxes: a row cut by the fold shows 6 px of a
9 px line, which reads as a smeared half-glyph rather than as "there is more below". The branch's own second commit was
written for exactly this and does not reach it on these three boards.

## What closes it

The template's body region must end on a row boundary on every board whose panel is shorter than the content - the same
invariant the branch's `Q715` commits describe, applied where the body height is rounded, not at the one row that
happens to land on the fold. The proof is the sweep's own line: 0 failed of 315 with T3 declared and emitted, on all five
boards with a panel. The frame is the second proof, and the row's exception list in `check_layout` is not a place to put
this: a named exception here would excuse every page converted through the template.

## One attempt, reverted

Rounding the body's own height to a whole number of line boxes in `hb_apps_ui.c` (`hb_app_body_h`: `h = (h / lh) * lh`)
made the sweep worse rather than better: 14 failed where the branch reads 12, and the two it added were `hidden content`
on cardputer and t-deck, because a body shortened by up to 8 px no longer shows content the hidden-content rule requires.
The twelve T3 frames were unchanged by it. So the cut is not the body's outer height: it is inside the row, or the fold
is not the body's bottom edge. Reverted, nothing of it is in the tree.

## The diagnosis, measured from the failing frame

From the branch's own sweep record (t-display-s3 07-settings; t-embed and t-embed-cc1101 carry the same numbers):

    panel 170x320, budget status 32 / header 75 / activity 66 / content 147
    the body's clip edge, read off every label inside it:  vy2 = 258
    the row that straddles it:  card y 251..274 (24 px), its label y 253..261, lh 9
    visible part of that label: 258 - 253 + 1 = 6 px of a 9 px line   -> T3

So it is not a row that is too tall and not the body's outer height: it is a **phase**. The body's bottom edge lands 5 px
into a line box, and every label below it records `vy1 > vy2` (invisible), which is why only the one row is named. For T3
the edge has to fall on the label grid - at or above 253, or at or below 262 - and a height rounded to a multiple of the
line height moves the edge by 0..8 px from an arbitrary phase, which is why the reverted attempt left all twelve red.

Where the alignment belongs: `hb_apps_ui.c`'s `body_fit()` already does it for the scrolling case - the body's height
becomes the sum of the whole rows that fit and the rest of the room goes to the panel's bottom padding - and the
paragraph branch does its own line arithmetic. The settings page reaches neither: its edge sits at 258 with `content 147`
from a body top of 107, so the height in force is not a whole-row sum. **Which builder owns the edge, measured:** not `body_fit()`. A probe on that function (a printf on its exits) prints
nothing when `07-settings` renders, and `screen_settings.c` builds the page through the template's own builder -
`hb_sheet_row()` into `pg.body` from a page grammar - so the edge at 258 is set by that builder and not by
`hb_app_body_fit()`. The fix therefore belongs in the template's page/body builder, where the rows are placed, and the
next step is that function's height arithmetic rather than the app body's.

**And the arithmetic is the defect.** `hb_sheet_page_begin()` (`screen_home.c:643-655`, the branch's own Q715 commit)
rounds the body's height to `sheet_pitch()` - `sheet_row_h() + 2` - and keeps one row of headroom. That is right for a
list of identical rows and wrong for this page: the settings page's cards are not one pitch. The frame's own card boxes
start at 49, 51, 77 ... with bottoms at 74, 100, 126, 152, because a section header, a switch row and a two-line row are
three different heights. A body rounded to a single pitch therefore cannot land on a card boundary on this page at all,
which is why the edge sits at 258 with a card at 251..274 and why twelve frames stayed red through every pitch-rounding
attempt.

The fix: round the body's height to the sum of the heights of the children it actually holds (plus the row gap), the way
`hb_app_body_fit()` does for an app body, rather than to a fixed pitch. On a page of identical rows the two agree; on this
page only the measured sum lands the edge on a card boundary.

## How to work it

1. `git checkout ui/sheet-page-template` in this tree (the build is not worktree-friendly: `make -s render` in a
   `git worktree` fails on "No rule to make target '../../.git/HEAD'", which the stamp rule needs - a second small defect
   worth a row of its own).
2. `cd host/render && make -s render && make -s sweep HB_OUT_DIR=/tmp/tpls`, then read the T3 lines.
3. The body height is rounded in the template's own builder; find where, and round to the line box rather than to the
   padding, so the last visible row is whole on every panel.
4. Back to main, and land the branch only when the sweep reads 0 failed.
