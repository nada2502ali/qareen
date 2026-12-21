# Page ownership in the frame record

The frame record says what is on the screen. It does not say which page an object is on, and the
cut-label rule (T13) needs that: a label that is off the window of the page this frame is of is a row
the page can travel back to, and a label on a page nobody opened is not this page's business at all.
Without the distinction, a scrolled settings frame reported 52 cut labels the rule could not place.

This page settles four things so the next builder does not guess them.

## 1. pg is an identity, not an index

Every object carries the identity of the page it belongs to. Two frames of the same page carry the
same pg; two different pages never share one. It is not the child's position in the screen's child
list: that list is in draw order, an index moves when a page is deleted and another is added, and a
number that moves cannot be compared between frames.

What the identity is: the address of the page's root object, recorded as a hexadecimal string, with
the frame's own commit beside it. Two frames of the same page in the same build carry the same
string; nothing compares pg across builds, because an address means nothing across builds and the
frames are already keyed to a commit.

If a page has no root to name - a page whose content is drawn straight onto the screen, or a scene
that never opened a page - the record carries no pg for its objects. That is the fallback: no
identity rather than a made-up one. The checker treats a missing pg as not placeable and counts it
in the off-page number below; it never infers a page from geometry.

## 2. The deciding pass

The active page is decided once per frame, before the walk, in this order:

1. Count the visible labels (v=1, non-empty text) under each top-level child of the screen.
2. The child with the most visible labels is the page. If exactly one child has any, it wins without
   a count.
3. A tie in the count breaks on the greater object count. A tie there breaks on the lowest child
   index. Both are written here so the same frame always decides the same way.
4. If no child holds a visible label, the frame reports no page. It does not fall back to the
   nearest, the last drawn, or the one that scrolled: a guess is how this instrument got here.

The decision is recorded in the frame as the pg of the chosen child, so a reader can see which
subtree the frame was read against.

## 3. Off-page is counted, never dropped

T13 evaluates reach only inside the active pg. Everything outside it is counted, and the count is
printed on every run and baselined like the frames are: `off-page labels` per frame, with the
baseline in `host/tests/offpage_labels.txt`. A frame that starts reporting more off-page labels than
its baseline is a change to review; one that reports fewer is a change to accept and the baseline
shrinks. Silencing a population and reporting zero is the same lie in a new coat.

The same rule applies to a second number the scrolled frame needs: labels entirely above the window
of the active page. Those are rows the page has scrolled past, they are expected, and the count is
baselined rather than ignored.

## 4. The duplicate that is not one

Before designing around a duplicate page, this was measured. The `pages` probe in the renderer enters
Settings three times in one run, scrolls the sheet to its version sentence, and counts each
top-level child:

    round 1: 3 top-level children
      child 0: 16 objects, 5 visible labels, hidden=0, above-screen labels=0
      child 1: 132 objects, 64 visible labels, hidden=0, above-screen labels=50 first='CONSOLE PIN'
      child 2: 19 objects, 11 visible labels, hidden=1, above-screen labels=0
    round 2: identical
    round 3: identical

So: no leak. Three top-level children, stable object counts, and the 50 above-screen labels are the
settings page's own rows, inside the scrolled subtree - not a second copy of the page. The expected
count after opening the sheet is 16 / 132 / 19 objects, and a run that reports more is a defect on an
8 MB device with a long uptime.

That measurement also corrected the design: page ownership alone would not clear T13 on this frame,
because the offending rows are on the page. The defect was in the emit path, and it is fixed: the reach
answer asked only whether a label's bottom edge was cut, and for a label above the window the visible
box is the intersection of the clip with the label's own box, so that edge equals the label's own bottom
edge by construction and the question could not be answered at all. It now asks both edges - cut at the
bottom, or above the window with the page travelled - and the same frame reports every one of its cut
labels as "scroll": 52 on the cardputer, 48 on the t-deck, 42 on each of the other three boards, zero
violations, with the rule unchanged and HB_REACH=none still failing it by row name.

So the settings-foot scene is on main and does not need pg. What pg is still for is the case this page
describes: a page with no root to name, where the record must carry no identity rather than a guess.

One thing about that frame a reader must know. Its version sentence contains the commit the image was
built from, so its pixels moved on every commit and no baseline could hold it. The harness now
substitutes a fixed string (HB_FAKE_VERSION, in the same family as HB_FAKE_APS), the frame record
carries `version_substituted`, and the check prints beside the frame name that the frame proves the
sentence is drawn whole and not cut and says nothing about which version shipped. Nothing yet proves
that the real QAREEN_VER reaches that screen on a device - a frame cannot, for the reason just given -
and the candidates are a boot log line printing the same string or a host test reading the label's text
back. That gap is stated here and in the commit rather than implied by a green sweep.
