# Item 8, plan: the 135 px panel gets its own grammar

The rule is (c) from the study. (a) is not taken now and, if it ever lands as an interim, it
lands under the strict rule: the declared count equals what the panel's content height
divides into, checked against the measured capacity, never shortfall zero. (b) cannot pay
for itself: it buys 14 of the 22 px and lands in front of item 10, which re-measures the
body anyway.

## The terms the 89 px actually comes from

The study found the row right for the wrong reason: it says a 25 px band and an 18 px header
and the tree has a 32 px band and a 0 px header, and the two errors cancel. So the plan
starts by naming the terms instead of a sum.

`hb_app_body_for()` (`components/qareen/src/apps/hb_apps_ui.c:62`) is the one place that
answers "how tall is the body", and the content height is:

    region   = hb_ui_app_region_max()        what the page can give once the strip yields (D87)
    avail    = region - bar_h - gap - chrome
    gap      = 16 when bar_h > 0, else 0
    chrome   = hb_app_panel_chrome()
    rows     = avail / hb_app_row_h(), rounded down, and the compact path when that is
               under three rows and bar_h > 0: avail = region - bar_h

At cardputer at `c0a5f29` the record says `status 32, header 0, actions 0, activity 14,
content 89`, so today content is the region itself: 135 - 32 - 14 = 89, with a 0 bar, no
gap and 0 chrome in the compact path. The 22 px is what three rows want beyond that.

The point of writing the terms down: a change to the status band alone moves the content and
nothing in the tree says so. That is the failure the row's own arithmetic describes, one
term at a time.

## The rule

1. One function answers the panel's capacity in rows: `hb_app_rows_max(bar_h)`, using the
   same terms as `hb_app_body_for` and returning a row count rather than a pixel height. It
   lives beside that function so the two cannot drift; if they ever disagree, the body is
   the wrong one to trust.
2. Every page declares its rows: `rows = min(three, hb_app_rows_max(bar_h))`. The declared
   count goes into the frame record beside `short`, because a field a checker may skip is a
   field that lies for free.
3. The record carries the terms, not only the result: `region`, `bar_h`, `gap`, `chrome`,
   `row_h` and `rows_max`, so a checker recomputes the capacity from the frame's own
   measurements instead of trusting a number the page typed.
4. The grammar at the panel: a page whose capacity is under three rows draws the record's
   own first row as its title and counters, and declares two. That is item 22's launcher
   answer generalised, and it is the one answer that stops the next twenty pages from
   becoming twenty findings.

## The checks

- `check_rows.py`, per frame: `declared_rows <= rows_max` computed from that frame's terms;
  the page drew no more rows than it declared; and `declared_rows` is present. A frame with
  no declared count fails, the same way a frame with no `short` field fails today.
- `short` stays in the record and stops being the gate. A page may be short and honest (it
  declared fewer rows) or short and wrong (it drew more than it declared). The gate is the
  second, not the first.
- The capacity recompute is the guard for the stale-arithmetic failure: it does not compare
  against 89 or any typed number, it recomputes from the frame.

## Red first, three plants

1. A page declares three rows on cardputer: `declared_rows <= rows_max` fails.
2. A page declares two and draws three: the drawn-rows check fails.
3. The status band grows by 7 px with nothing else changed: `rows_max` drops, a page that
   declared three fails, and no shortfall was involved. This is the plant that would have
   caught the row's own two-terms-cancelled sentence.

## What the critical review must attack

- Whether capacity can be known before layout: `region` depends on the strip's give-back, so
  `rows_max` may be a question only the layout can answer. If so the declaration is checked
  after the fact and the check has to say which of the two it is.
- The compact path: `avail = region - bar_h` drops the panel's chrome, and a capacity
  function that recomputes the same expression is a second copy of the arithmetic unless it
  is the same call.
- `declared_rows` against `hb_app_body_fit()`: the fit already cuts a body to whole rows, so
  the two can disagree. Which one is the truth, and what the check does when they do.
- Whether any page's "three rows" is a claim about the record or about a row of a specific
  height, since a page that changes `row_h` changes its own capacity.

## Order of work

Record fields, then `hb_app_rows_max`, then the per-page declaration, then `check_rows.py`,
then the three red proofs, then the sweep at head with the 16 named frames moving from
`short` to declared. Nothing in `src/` before the review.
