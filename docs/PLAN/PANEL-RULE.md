# The rule for a panel that holds fewer rows than the page was designed for

Measured at the commit this file lands with, on the 135 px cardputer, from each frame's own record.

## The rule

1. **The capacity is a measurement, not a constant.** `hb_app_body_for()` sizes the body, and the body's own
   height divided by `hb_app_row_h()` is what the panel holds. The record carries it as `rows.max`.
2. **A page past the capacity scrolls, and that is its grammar.** `hb_app_body_fit()` keeps the body at the
   region's height and lets it scroll (Q397), so the rows past the fold are reachable. The record carries what
   the page built (`rows.total`) and what the body drew (`rows.drawn`), so the scroll is a number, not a guess.
3. **Nothing is called lost that a person can reach.** The fit note draws only for the three losses that are
   not reachable: a bar that overflowed, a row source that could not be read, a label that had to be cut. The
   shortfall against the design's three rows stays in the record as `short` and does not draw.
4. **A page that draws no row on a panel with capacity is a defect**, and `check_rows.py` fails it, per board,
   inside the sweep and on its own self-test in the gate set.

## Why the rule is not "declare fewer rows"

The queue's first answer was that a page declares the rows it will draw, so the shortfall goes to zero. It does
not survive the measurement below: on this panel the pages build between 2 and 15 rows, and eleven of the fifteen
build more than they can show. A page cannot "declare" two and draw fifteen; the scroll is the honest grammar, and
a declared count would have been a second number with no truth when the two disagreed.

## The measurement, cardputer at this commit

    frame              max  drawn  total
    04-mission-center    3      3     13
    06-terminal-typed    2      2      2
    06-terminal          2      2      2
    10-csi-motion        2      1      4
    app-csi              2      1      4
    app-files            2      1     15
    app-ir               2      2      4
    app-logs             2      2      8
    app-mission          3      3     13
    app-monitor          2      1      8
    app-nfc              2      2      4
    app-sensors          2      2      2
    app-settings         2      2      3
    app-subghz           2      1      3
    app-terminal         2      2      2

Fifteen frames with a row body; eleven scroll past what they drew. The two mission pages hold three rows because
they carry no action bar, which is the same arithmetic with a 0 bar and not a special case.

The other four boards hold three rows on every page, so this rule is about the smallest panel and changes nothing
on the larger ones.

## What the rule does not decide

Whether a page that scrolls fifteen rows on a 135 px panel should instead present a summary is a design question
about that page, and it belongs to that page's row rather than to the panel's rule. The rule says how the panel is
measured and how the page states what it holds; it does not tell a page what to put in its rows.
