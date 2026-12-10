# The mission page in four pages: what fits, measured

Measured on the t-embed at 170x320, the tightest board, from `04-mission-center.layout` at 6c38525: the body is 177 px
(y142 to y319) and the page holds 485 px of content, so 408 px of it is below the fold. That number is not a budget
problem to be argued with; it is five sections sharing one scroll.

## What each section costs, in pixels on that panel

| Section | Content | Height |
|---|---|---|
| State | the state sentence, three lines here ("NOT SET UP YET" + "No key has been trusted on this device.") | 60 |
| Counts | Bound, Expiry, Out of scope, Gate refusals, Case, Artifacts - six rows | 126 |
| Assessment | the label and its value | 31 |
| Record | Name, Target, Token, Operator - four rows | 88 |
| Caveat | the note as it wraps at 170 px | 180 |

## The split, and why each page fits

1. **State** - the refusal row when there is one, then the state sentence. 82 px at worst, 60 in the ordinary case. A
   person opening the screen is asking one question and this page answers only it.
2. **Counts** - the six count rows and the assessment value. 157 px of 177. This is the page that comes closest to the
   edge, and it fits without shrinking a row.
3. **Record** - the case state row, then Name, Target, Token, Operator. 110 px. The case detail and the identity rows
   belong together because they are the same question - what is this record and whose is it - and the refusal sentence
   is not repeated here; it is the State page's.
4. **Caveat** - its own panel sized to the note, no navigation row, the header's back control as the exit. The note was
   180 px at this width and the body under a header is 177, so it did not fit by three pixels. Re-wrapping was not the
   answer: the note already drew at full body width, so its height does not change when the badge and band go. The copy
   is shorter instead, and measured: the note now draws y475-624, **149 px**, which leaves 28 px of the 177. The new
   sentence keeps every fact the old one carried - the refusal, what the token names, that the device verifies it, and
   that unlocked actions are written into the case - and drops the words that were doing no work.

Navigation is one row of four one-word values - State, Counts, Record, Caveat - which is what a two-button board can
operate (D141: short press moves, short press activates).

## The rule this page has already been refused by

`check_hidden_content.py` failed the tree when a row sat below the body's end, and the first attempt at this split was
reverted because the mission page still hid 348 px. So the order of work is: split, render, read the frame, and only
then believe it. If Record does not fit once the case detail grows a line, it becomes two pages - it does not get a
raised ceiling, because a ceiling is the permissive branch with a number written on it.

## Measured against the real body: the 177 px in the table above is wrong, and four pages do not fit

The first pass at the C put the numbers above to the test and the body turned out to be about **100 px**, not 177: the
action bar starts at y272 on the t-embed and the body ends above it, so a page holds the navigation row (15 px) plus
three single-line rows (66 px) and no more. Measured on the frames from that pass, then reverted:

- nav + 3 rows: fits (State, Record, Owner and Caveat all reported `hidden:0`).
- nav + 4 rows: Counts reported `hidden:15`, Owner `hidden:29` - and Owner's fourth row wraps to two lines because
  "Assessment" and its value do not share a line at 170 px.

Eleven rows (Bound, Expiry, Out of scope, Gate refusals, Case, Artifacts, Assessment, Name, Target, Token, Operator)
therefore need four row-pages at three rows each, which makes six pages with State and Caveat - and six one-word values
do not fit a 170 px navigation row. The three ways out are a decision, not a measurement:

1. **The navigation row moves into the panel title** (the line that says ASSESSMENT SCOPE today), freeing its 15 px so
   each page holds four rows. Five pages then work: State, Counts, Record, Owner, Caveat. What is lost is the visible
   row of values a two-button board moves along (D141), so navigation needs a different affordance.
2. **Fewer rows by merging facts** - Bound with Expiry, Case with Artifacts - which is a copy decision and would make
   two rows carry two facts each, the thing rule 12 warns about in a different place.
3. **Six pages with a two-value navigation** (previous / next), which keeps the rows intact and costs a press to move
   between pages rather than showing where you are.

The C for the split exists and was reverted rather than carried half-applied; the frames above are what it measured.
