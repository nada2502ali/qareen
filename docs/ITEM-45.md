# Item 45: the axes band, and the fix

**State:** closed at `1867a021`. The rule is `host/render/check_bands.py` (the `bands` gate) and the fix is in
`components/qareen/src/ui/hb_ui.c`. After it: the sweep reads 350 frames 0 failed, the rule reads 0 bands over 315
records (261 judged, 54 NOT RUN for population), and the suites read 83 of 83. The section below is the plan as it was
written before the work; "Attempted and reverted" records the first try and why it broke E4.

## The defect, in two sentences

The axes line's box is sized for a sentence that is not on the glass. The budget reserves rows from the FULL text
(`hb_ui.c:870-880`: narrow panels cap at 2, and `NOTHING SEEN / NOT CONFIRMED` needs 2, so `b.axes_rows = 2` and
`header_apply` sets the label to 2 * line_height = 31 px), and the draw path then measures the width the label was
actually given, finds the full words do not fit it, and folds to `NOTHING SEEN` - one row of ink in a two-row box
(`hb_ui.c:1110-1117`).

That is row 11v's shape one layer deeper. 11v closed the fold taken at draw time; it left the width.

## Why the obvious fix is wrong

"The width the row will give it is geometry the budget already has" was true before E4 and E4 is the record of it
failing: the row's arithmetic expected a width, the label was laid out 31 px narrower, the full words were judged to fit,
drawn, and shortened with a dot - a status band ending `CONFIR...` on the board where the band is the only place the
verdict appears (E4, five frames). A budget that decides the text from that estimate alone re-opens E4.

Shrinking the label and the header inside `axes_draw` after the text is chosen is the other tempting fix: it leaves the
content region sized by the budget with a gap under a shorter header, which trades this defect for a second one.

## The fix: one decision, corrected once by measurement

1. **The text is decided once, in the budget**, from the estimate the budget already has, and stored as the one answer
   both paths read. The draw path decides nothing; it draws that answer.
2. **The height follows the answer**: `b.axes_rows` and the header band come from the text that was chosen, not from
   the full string, so a folded string cannot be budgeted at the unfolded height.
3. **One re-take, against the measured fact.** If the draw finds the laid-out width narrower than the estimate and the
   chosen text does not fit it, the text is re-decided once from the measured width and the axes rows and band height are
   re-derived from it - heights only, no rebuild, no second build of the page. **At most once**: a second mismatch after
   that is a named failure printed with both widths, not another pass. One re-take is a decision corrected by evidence;
   a loop is the two-places-computing problem wearing a different hat.

The invariant: the box the label gets is the box its text needs, by either path, and there is one place that decides
which text that is.

## The tests, all of which can fail

- `host/render/check_bands.py` - red today at 93 entries, every one `NOTHING SEEN` at box 31 px for 16 px of ink on 36
  pages. The fix is done when it reads green over a sweep, and not before.
- **The 21 px control**: `cardputer` home, `WHAT IT NEEDS` and `WHY` are both 21 px for 16 px of ink - padding that
  belongs. `check_bands` must stay quiet on them (it is quiet on them today; that is the control).
- **The E4 frames**: the regression that closed E4 is that the band must not end in a dot on any panel. It stays beside
  the control, so the guard that closed E4 is watched by something that can fail.
- The two mismatching widths in step 3 must be printed when the once-only re-take fails, so the next reader sees the
  estimate and the layout rather than a verdict.

## What to read first

`components/qareen/src/ui/hb_ui.c:800-905` (the budget and `axes_rows_needed`), `:1088-1125` (the draw path and the
measured width), `:1245-1265` (`header_apply`, where the heights are applied).

## Attempted and reverted, 2026-12-13: what the first try showed

The three steps were written and reverted in one run; nothing of it is in the tree. What it proved, and where it broke:

- **The band fix works when the decision is right.** With the text decided in the budget from the estimate, `t-embed`'s
  `NOTHING SEEN` went from box 31 px to box 15 px for 16 px of ink, and `check_bands.py` read green over the whole sweep
  (315 records, 261 judged, 0 bands, 54 NOT RUN for population).
- **It broke E4 on `cardputer`.** The status band was drawn as `NOTHING SEEN / NOT CO...`: the full words chosen, the
  box one row tall, and LVGL dotting the last line. Five frames failed the sweep (02-wifi-lab, 02-wifi-refused, app-wifi,
  app-gpio, fitnote), so the change was reverted rather than pushed.
- **Why the re-take did not fire.** On that panel the label's real width is far narrower than both the estimate the
  budget uses and the laid-out width the draw path could read at that moment (`lv_obj_get_coords` answered wide enough
  for one row), so the row test computed `need == rows` and the disagreement never appeared to be one.

The conclusion for the next attempt: the width the label is actually given is a **flex** result, and it is not knowable
before the row is laid out nor reliably readable during the draw. So the decision has to be taken **after** the row is
laid out - measure the row's resolved content width, then decide the words, then apply the heights - rather than before
it with an estimate and a re-take. That is one decision, taken later, with the real number; the estimate path is the one
E4 already disproved.
