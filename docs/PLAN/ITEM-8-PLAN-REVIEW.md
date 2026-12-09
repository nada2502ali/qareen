# Item 8, plan review: the capacity already exists, and the declaration is the wrong shape

Read against `components/qareen/src/apps/hb_apps_ui.c` at `931a7ae`. Three of the plan's
steps change; one is dropped. The rule (the panel gets its own grammar) is unchanged.

## 1. The capacity is already computed, and the typed number is the floor

`hb_app_body_for()` ends with:

    floor_px = 3 * rh;                      /* the record's three rows, typed */
    body     = (avail / rh) * rh;
    s_shortfall = body < floor_px ? floor_px - body : 0;

So the capacity in rows is `body / rh` and it is already there. What is typed is the
*three*: the page is judged against three rows on every panel, which is the constant the rule
has to replace. A new `hb_app_rows_max()` beside it would be a second copy of the same
arithmetic, which is the defect this tree keeps finding. **Plan step 1 changes:** no new
function. `floor_px` becomes the capacity (`hb_app_row_h() * hb_app_rows_max(bar_h)` is not
needed; the floor is `rows_max * rh` where `rows_max` is what the panel can hold), and the
one function that already answers "how tall is the body" keeps answering it.

## 2. The header term is not a term, it is a branch

The plan lists a 0 px header as a term. It is `hb_app_panel_chrome()`'s
`hb_ui_header_in_box()` branch, and the pad is already panel-dependent (`dh < 200 ? 3 : ...`,
so 3 px at 135). So the record does not need a "header" field added; the term to record is
`chrome`, which is what the function returns, and the branch it took. Recording the branch
name rather than a number is what makes the next reader able to tell which of the two shapes
drew.

## 3. A declared row count is the wrong instrument; read the drawn rows

The plan asks every page to declare `min(three, rows_max)`. That is ten views typing a number
that the body already knows, and `hb_app_body_fit()` already cuts the body back to whole rows
and holds `s_body` at frame time. A typed declaration can disagree with what was drawn, and
then the check has two numbers and no truth. **Plan step 2 is dropped.** What the check reads
is the drawn row count from the body the fit held, against the capacity computed from the
frame's own terms. That is the same shape as the owner mark's state: read the widget, do not
ask the page.

## 4. The gate becomes one comparison, and `short` keeps its job

    drawn_rows <= rows_max      (both from the frame's own record)

A page that draws three rows into a two-row panel fails. A page that draws two into a two-row
panel passes, and its `short` may still be non-zero, because `short` measures against the
design's three rows and that is a fact about the page, not a defect. The plan had this right;
the review only removes the declaration that stood between the two.

## 5. What the plan got right and stays

- The terms in the record, so a checker recomputes rather than trusts. Narrowed to `region`,
  `bar_h`, `gap`, `chrome` (with its branch), `row_h`, `rows_max`, `drawn_rows`.
- `short` stops being the gate. Unchanged.
- The three plants, including the status band moving alone. That plant is the whole reason
  the row exists: it is the failure a typed 89 would hide and a recomputation cannot.
- Nothing in `src/` before this review. Held.

## 6. One thing the review could not settle, for the code step

`region` comes from `hb_ui_app_region_max()`, which is the largest region the page can give
after the strip yields, so it is knowable before layout. `drawn_rows` is not: it is only true
after `hb_app_body_fit()`. So the check is a frame-time check and cannot be a build-time one,
and the code step must say so in the checker's own words rather than implying a static check.

## Order after this review

Record fields (`region`, `bar_h`, `gap`, `chrome` and its branch, `row_h`, `rows_max`,
`drawn_rows`), the capacity replacing the typed three, `check_rows.py` reading the two
numbers off the frame, the three plants, then the sweep at head with the sixteen named frames
explained rather than removed.
