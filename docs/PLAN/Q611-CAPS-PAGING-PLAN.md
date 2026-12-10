# Q611, the design half: what pages and what scrolls

The owner's decision, 2026-12-10 04:50, and the reasoning behind it, so the question does not come back:

> the choice follows the shape of the content, not the size of the board. A list is browsed, and scrolling is the
> affordance a person already expects for a list; 18 pages of two rows each is worse than one scroll, because paging a
> list makes the reader lose the list. A document is read, and a document pages.

So:

* **The register list scrolls**, on the boards that can drive a scroll, and its hidden pixels stay named and measured
  in `host/tests/scroll_pages.txt` (1106 on the cardputer, 936 on the 170 px boards).
* **The claim detail pages page**, with the mission screen's model: page name plus a counter in the title line, no
  navigation row, page breaks where the rows break, and a page count derived from the content rather than a constant.
* **The invariant that comes with it**: a scroll is allowed only on a board where something can drive it. That is why
  the t-display-s3 lines sit in `hidden_debt.txt` under Q606 and nothing else.

## Why the list is not paged

Measured from the frame on 2026-12-10 (`08-capabilities`, packed by item height into the body's own height, title line
repeated on each page):

| board | body | content | items | pages |
| --- | --- | --- | --- | --- |
| cardputer 240x135 | 103 px | 1263 px | 39 | 18 |
| t-deck 320x240 | 89 px | 1380 px | 71 | 23 |
| t-embed / t-display-s3 170x320 | 147 px | 1278 px | 39 | 11 |

Five pages of 103 px allow 425 px of content for 30 claims, which is 14 px a row: one text line with no padding, and
no room for the state word beside the name. One-line rows at 22 px still give about ten pages on the cardputer. A
30-claim index cannot be a five-page document, so paging was the wrong instrument for it. The number is the argument,
not the size.

## Section headers in the list

They already exist: `REFUSED`, `GATED`, `STUB`, `BUILT` are drawn as their own rows between the groups, and the list
is sorted into them. What an eight-screen scroll lacks is not the labels but a way to jump between them. Judged and
**not taken**: a jump needs a key binding on the list, and on this screen NEXT and PREV are free only because the list
does not page, so binding them to a section jump would make the same two keys mean "next section" on the list and
"next page" on the detail pages of the same screen, one press away from each other. The labels cost four rows and buy
the reader the order; a jump would cost a second meaning for the same keys, which is the thing the owner's rule
against a second navigation model is protecting.

## The detail page pager

* Page count is derived: after the page is built, its children are packed in draw order into the body's height, the
  title line's height is reserved on every page, and the resulting page count is what the counter shows.
* The title line is the page's name plus `n/N`. The name is the claim's id and name, already there.
* NEXT and PREV move a page and **do not wrap**. This line read "and wrap" until the owner's rule at 07:15 on
  2026-12-10, which supersedes it: a wrap hides where the person is on a device that carries an `n/N` counter, and a
  refusal has to be drawn rather than silent. The last page returns false and says it is the last page.
* The turn is registered, not wired: `hb_app_set_page_turn()` is the hook the mission screen now uses and proves
  (Q613 closed). NEXT never reaches a widget - LVGL takes it for focus movement - so a pager that listens for a key
  on a widget is dead code, which is what the mission screen's handler was for a day.
* Nothing is dropped to make a page fit: the packer breaks where the rows break, and a single item taller than the
  body is one page of its own (the same case the app body's fit handles).
* The page is measured by `hb_app_measure_overflow()` after the current page is the only one shown, so the frame
  record says hidden 0 on a page that fits and a non-zero number on a page that cannot.

Scenes: `08-capabilities-gated` and `-refused` render page 1; `HB_CAPS_PAGE=n` selects another page for the harness,
the same knob shape the mission split uses (`HB_MISSION_PAGE`). The sweep's per-page expectations read the counter
from the frame, so a page count that drifts shows up as a diff rather than as a silent second page nobody renders.

## Built, measured, and stopped: the paragraph page

The pager was built and taken out again in the same run, because it lands on one case that is a decision and not an
implementation detail. What it did, measured on the frames before it was reverted:

* The detail pages page with a derived count: `1/4` to `4/4` on the cardputer for C31, `1/3` for C17, `1/2` on each
  170 px board and on the t-deck, the counter riding with the state word so the claim's name is never shortened.
* Every page measured hidden 0 except one: C31's WHY paragraph is about 205 px on the cardputer and its page holds
  103. A paragraph is a single label, so the packer gives it a page of its own and that page hides 102 px.
* That page is body-scroll, but LVGL draws **no scrollbar** for it - the frame's pixels carry no bar-coloured column
  at all - so `check_scrollbar.py` refuses it: "has 128 px below its box (two rows is 30) and draws no bar". The
  surface was also recorded as `body` rather than `body-scroll`, because scrollability was decided after the measure
  rather than before it.

A second question joins it under the same rule: the paragraph page hides 102 px and draws no bar, so on that page a
person is at the end of what they can read and nothing says so. The owner's 07:15 rule - a refusal has to be drawn,
not silent - applies to a page that cannot show its content exactly as it applies to a page that cannot turn.

So the open question for the owner, with the three shapes it can take:

1. **Split the paragraph across pages.** Correct for the reader, and it needs a text-splitting path this tree does not
   have: a label drawn in two parts, measured in two parts, with the break inside a wrapped paragraph.
2. **A named exception in the scrollbar check** for a page whose single visible child is taller than its container -
   the page cannot show a bar for content it cannot scroll to a next page, and the reader is on a page with a
   paragraph that runs off the bottom.
3. **Cut the claim's WHY on the cardputer.** Not available: the standing rule is that copy does not move or shrink to
   suit the instrument.

Nothing of the pager is in the tree; the tree at `bae2d8c` renders 300 frames with 0 failures, and this document is
the record so the next run starts from the measurement rather than from the build.
