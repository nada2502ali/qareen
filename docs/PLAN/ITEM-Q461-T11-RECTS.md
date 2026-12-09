# Item Q461: T11 reads both populations, and the launcher frame that proves Q458

State: plan, written against `e2451d2`. Implementation not started. Q461's row is not in the tree's
mirror of the ledger yet; the audit is authoritative for its numbering and its text, and per the
standing rule a fix whose row is not in the mirror is not done, so the row lands with the fix.

## What the row is

Q461: T11 (Q457) reads only the drawn-text population, so the launcher's own content - which the
record carries as rects, not texts - is checked by no rule. T11 must read both populations with one
filter. Q461 also closes Q458: the Files tile has to be shown gone from the rect population on a frame
whose storage never mounted, with the rest of the page intact.

## What the tree does today

- `host/render/check_layout.py:480-500` builds `boxes` from `texts` only, skipping entries with
  `v` false or an empty string. The comment says why: on 07-settings the rects array is empty, so a
  rect rule would have passed the broken page that T11 was written for.
- The record's rect population is a different shape: `{"what": "tile.label", "t": "GPIO",
  "x1": ..., "y1": ..., "x2": ..., "y2": ..., "tw": ..., "k": 1, "tr": 0}`. `what` is a dotted name
  (`header.box`, `tile.icon`, `tile.label`, `tile.badge`, `footer.key0`), `t` is the string drawn in
  it or empty, and a rect with an empty `t` is a box, not a string.
- On `01-launcher` the rects carry 24 entries on t-embed and the texts carry one. The launcher's
  visible content is entirely in rects.

## The decision the rule needs

A rect with no `t` is a container, not a drawn string: `tile.box` and `tile.icon` carry no text and
overlap each other and their labels by design. So the rule reads the rect population filtered to
rects that carry a non-empty `t` - the same filter T11 already applies to texts (`v` and a non-empty
string) - and compares those against each other and against the text boxes. That is the "one filter"
the row asks for: one function that turns either population into `(label, x1, y1, x2, y2)`.

Consequence to check in the review: the same string drawn twice (a tile label and a footer action
that repeat it) is not an overlap unless their pixels overlap, which is what the rule measures. The
key is the pixels, not the string.

## The scene Q458 needs

The Files tile is not on the launcher's first page on any board: page one carries Wi-Fi Lab, BLE Lab,
GPIO, Sensors on t-embed and t-display-s3, six tiles on t-deck, and the footer says "15 MORE". So a
frame that can show the Files tile gone needs one of two things, and the plan picks the first:

1. A harness knob for the launcher's page, `HB_LAUNCH_PAGE`, beside the `HB_TYPE` and `HB_NO_STORAGE`
   knobs the harness already has, so a scene can be a frame of the page that holds Files.
2. A board whose first page happens to hold Files. Rejected: it makes the scene a fact about a
   board's tile count rather than about the mount.

Open question for the review: is the Files tile's absence on the first page a layout choice (the
launcher paginates by category) or a defect? The audit's Q458 row says the fail band names a card and
no code path can mount one; nothing in it says which page the tile belongs on. The plan takes the
page as it is and adds the knob.

## The rule, both directions

- Mounted: the Files tile is present in the rect population of the launcher page that holds it.
- Absent (`HB_NO_STORAGE`): the same scene draws no tile whose label is Files, and the other tiles on
  that page are unchanged in count and order.

Two directions, each planted:

1. Plant a frame that says storage is absent and draws the Files tile: the rule must fail naming the
   tile.
2. Plant a frame that says storage is mounted and draws no Files tile: the rule must fail naming the
   missing tile. Without this direction the rule is satisfied by a launcher that never draws Files.

And T11's own negative, which the audit already ran once for Q457: two rects with overlapping pixels
must fail, proven by planting a rect whose box sits inside another's.

## Order of work

1. One filter: `drawn_boxes(record)` returning texts and rects that carry a string, with the reason
   written at the function.
2. T11 uses it. Sweep on the tree as it stands: every frame that goes red is a real overlap the
   texts-only rule could not see, and each one is either fixed or entered in `INTENDED_OVERLAP` with
   a reason a person can read.
3. `HB_LAUNCH_PAGE` and the scene `01-launcher-files`, in `REQUIRED_SCENES`.
4. The new rule, its two planted directions, and the row in the mirror.

Step 2 is the one that decides the size of this item: if the launcher's rects overlap each other by
design (a badge on a tile's corner, an icon over its box), the rule needs those pairs entered with
reasons. Measured on `01-launcher` at `e2451d2`, with the same filter and the same one-pixel
tolerance T11 uses, on all five boards: t-deck 20 labelled rects and 0 overlapping pairs, t-embed 13
and 0, t-embed-cc1101 13 and 0, t-display-s3 13 and 0, cardputer 11 and 0. The tile boxes and icons
carry no string, so the filter drops them, and the labelled rects on that page do not touch. The
launcher is therefore a page the rule can read with no exception list at all - the count of intended
overlaps on it is zero, measured, not assumed - and the exception list this item may need will come
from the other pages the rect population opens up, if any.

## Two findings from this run, before any code

**The shell's output does not reach the record once a command runs.** Typing `apps` and pressing enter
on the t-deck (`HB_TYPE=$'apps\n'`, `06-terminal`) leaves the record with the chrome, the panel header
and the chip labels, and no entry at all for the output label: the label's text changes from
"QAREEN shell" to the command's listing, the listing is taller than the 35 px body, and a label that
is not wholly drawn is not in the record. So a frame of a command whose output is longer than the body
proves nothing about what the command printed, and Q303 closed's frame cannot be built until this is settled.
That is a row of its own, and it is the same shape as Q466: the thing exists, the record does not
carry it, and no rule can fail on what is not there.

**Q303 closed's fix is one line and it is not proved.** `cmd_apps` in `app_terminal.c` walks `hb_app_count()`
and never asks `hb_caps_app_available`, so the shell names the Files app on a board with no card while
the launcher hides it. The line is written and reverted in the same run: with the output label missing
from the record, there is no frame that can show the difference, and a fix whose instrument does not
exist is the thing this item is about. It lands with the first frame in which the shell's own output
is in the record.
