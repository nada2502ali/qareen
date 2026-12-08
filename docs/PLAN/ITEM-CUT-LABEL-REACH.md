# The cut-label row: a cut label, and whether anything can reach the rest of it

State: plan, measured at `36ce611`. No code changed yet. The audit's numbers for this row and its two neighbours are not in this tree's mirror yet; they are referred to by what they are until the next drop brings the rows, because a citation of a number with no row fails the register gate and inventing the row is the divergence the mirror exists to stop.

## What the row says, and what the record actually holds

The row says a clipped label leaves the record. Measured at `36ce611` on the t-deck with
`HB_TYPE="apps\n"`, it does not: the terminal's output label is in the record with `v: 0`, its whole
string, its box (`y 114..368`), the parent's box (`y 114..149`), the height its content needs
(`sh: 255`) and the part that survives the clip (`vy1 114, vy2 149`). The evidence was there and no
rule read it. That makes the row a rule first, and only then, if the arithmetic is wrong about which
edges were cut, a change in `collect_texts`.

## The measurement that decides the rule's shape

Every cut label in the sweep sits under a scrollable ancestor, so "an ancestor scrolls" discriminates
nothing:

| board | frames | cut labels | under a scrolling ancestor | not |
| --- | --- | --- | --- | --- |
| t-deck | 24 | 169 | 169 | 0 |
| t-embed | 24 | 159 | 159 | 0 |
| cardputer | 24 | 200 | 200 | 0 |

`scroll` and `continues` do not separate a healthy page from a broken one either: `06-terminal` with
the listing overflowing its 35 px body and `07-settings`, which is whole, both report `scroll: 0` and
`continues: 1`.

And the harness's own scroll fixture does move the terminal's body - `HB_SCROLL_PX=20` gives
`scroll: 15` and moves the label from `y1 114` to `y1 99`. So "the toolkit would scroll it" is true of
a page an operator has no way to scroll: the terminal is a keypad page with a focused field, and
nothing on it scrolls the body.

## The fact the record is missing

Not the cut, which it has, and not the geometry, which it has. The missing fact is **whether the page
draws a way to reach the part that is cut**. That is a product statement, not a toolkit one, and it is
the difference between a body that scrolls because LVGL says so and a body a person can move.

Proposed: each cut label carries `reach`, one of

- `shown` - the whole string is drawn, nothing is cut (`v: 1`), the field is absent or 1;
- `scroll` - the page draws a scroll affordance for the body that holds it, and the record names the
  affordance's own rect so the rule can check it is on the page;
- `none` - nothing on the page reaches the rest. This is the defect state, and a frame that carries it
  fails the rule.

`none` must be the default when the page says nothing, so a new page that overflows is red until
somebody decides how its content is reached. A default of `scroll` would make the rule green by
silence, which is the defect this row is about.

## The rule, both directions

1. A frame whose cut labels are all `shown` or `scroll` with a drawn affordance passes.
2. A frame with any cut label marked `none` fails, naming the label, its box, its parent's box and the
   height its content needs. Planted direction: the terminal's listing today, which is `none` and
   must fail naming the label.
3. A frame that claims `scroll` but draws no affordance fails. Planted direction: a copy of the
   terminal scene with `reach: scroll` and no affordance drawn.

## What the product has to decide, not the rule

The terminal's listing is the first `none`, and the fix is one of two things, both of them product
decisions rather than mine:

- the body scrolls under the keypad (the encoder or the arrows move it), and the page draws that it
  can - a scroll affordance in the panel header;
- or the shell shows the last whole line and says how many lines are above it, which is what a
  one-line-per-row shell on a 135 px panel can honestly do.

The rule lands either way; which one the terminal takes is the next conversation, and the terminal-body row (the body
being 35 px at all) sits beside it.

## Order

1. `reach` in the record, defaulting to `none`, with the reason written where it is emitted.
2. The rule, with the two planted directions above.
3. The terminal's own decision, which is the conversation, not this item.
