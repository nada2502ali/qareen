# The status strip, rewritten as one pass

The strip is the only band on the page built as nested LVGL flex containers, and it is the only band whose
contents are never drawn on the smallest board. This is the plan for replacing it, with the measurements
that decided it.

## What is wrong, measured

- The right cluster (clock, Wi-Fi, BLE, battery, percentage, temperature, storage tag) is laid out at
  226..225 on the cardputer - a box of negative width - and its children sit at x 85..123, a hundred
  pixels to the left of it. Nothing inside a box like that can draw, and on every board the clock and the
  battery are therefore never drawn at all.
- The shedding loop is not the cause. On the cardputer it measures 187 px of content against 212 px
  available and stops with "fits".
- Giving each cluster the width its own visible children need does give it a real box (right cluster 0 to
  125 on the cardputer, 58 on the t-embed). The children do not move into it.
- Marking the cluster and every child layout-dirty and updating does not move them either.
- The clock label grows from "--:--" (23 px) to "14:07" (35 px) after the cluster's width was measured, so
  even a correct sum says 125 where the children need 137. Sizing the clock for the widest time it can show
  does make it draw - 85..123 inside a parent of 85..225 - and it surfaces a cut label in the defense
  page's header ("defense RF" visible 34 px of 16 px lines).

Two passes disagree about where the children start and the later one wins. Patching the widths cannot
settle that, which is why the fix is a rewrite and not a patch.

## The rewrite

The app box's header band in `hb_toolkit.c` is the model: it computes one `lv_area_t` per item, draws each
with `lv_draw_label`, and registers each box with `hb_lay_add`, so the box that is planned is the box that
is drawn and the layout report can see it.

The strip becomes the same shape:

1. One pass computes the width of every item that may be shown - badge, brand, version chip, SIM chip,
   clock, Wi-Fi, BLE, battery, percentage, temperature, storage tag - from the faces they are drawn in.
2. The shed order is applied in that pass, left to right in priority: brand first, then the temperature,
   then the storage tag, then the version chip and the percentage, and the clock and the battery are the
   last two standing. A handheld that keeps its own name and drops its battery has the priorities upside
   down, which is what the current order does.
3. The clock's box is sized for the widest string it can show ("00:00"), never for the one it happens to
   hold: a label that grows after its parent is measured is how this started.
4. Each item is registered with `hb_lay_add` under a `strip.*` name, so a frame checker can assert that the
   clock and the battery are inside the strip and that nothing is drawn outside the panel.

## What the rewrite has to prove

- A cardputer frame with the clock and the battery in it: the first frame where that corner is not empty.
- Whether the defense page's cut label ("defense RF", 34 px visible of 16 px lines) goes away with it. If
  it does, the two-passes symptom was one cause and not two, and that is worth knowing. If it does not,
  name which of the two causes it now looks like: either the strip's stale pass is one instance of a
  pattern that other bands share, or the defense header has its own height disagreement and "two passes
  disagree" does not explain it.
- The t-embed strip, where something may honestly still have to go: the answer there may be the clock.
