# The approved screen set

This directory is the design sheet the launcher is being built against, kept in
the tree so a screen can be checked against it without a browser and a link that
may have expired.

- Hosted page: https://files.instinct.com/rpqq7ztsuqvh-qareen-redesign-one-knob-no-lies
- File: file-01M9DK50VWTSFW6XRXB96P274N, generation 40, revision
  filerevision-01M9FMPTVGXTW2GZWRQ1A52TX, 35 screens, approved by the owner on
  2026-12-10 ("الشيت اللى انت باعته ممتاز اعتمده").
- `src/` is the sheet's own source, restored from that revision: `screens.ts`
  holds every screen and every string on it, `App.tsx` the frame composition,
  `style.css` the metrics, `register.ts` the defect register the sheet answers.

## The PNGs

One file per screen, `NN-name.png`, 170 x 320 - the panel, at its own size, not a
scaled picture. They are rendered from `src/` by `render.sh`, in the same
Chromium the hosted page draws in, so the geometry is the sheet's geometry.

One difference worth knowing: the sheet sets its type in the browser's monospace
face, and this machine does not have the face the hosted page was drawn in, so a
line of body text can break a word earlier or later here than it does on the
hosted page. The words, the boxes, the icons and the selection are the sheet's.
Where a PNG and the hosted page disagree about a line break, the page is right.

## What it is for

A screen rebuilt to this sheet is checked against its PNG frame by frame. It is
not a style guide and it is not a mock: it is the approved drawing of the thing
the firmware has to become, and a screen that cannot be drawn this way because
the tree lacks the capability says so on its own glass rather than changing the
drawing.

## The law this sheet is drawn under

An element's size is fixed by what a person can read on the device, not by how much room the panel has. Text does not
get smaller to fit a smaller screen, icons do not shrink, and padding does not collapse. What changes from panel to
panel is how many pages a set of elements takes: a 240x135 panel gets more pages, not denser ones, and a 320x240 panel
gets fewer, with the extra width going to the card rather than to the type. The count line on every screen states that
truth, and it is derived from the panel it is drawn on rather than typed into the drawing. This holds for all
thirty-five screens and for every screen added after them, and it is the rule most likely to be broken first by
whoever draws screen thirty-six. The app pages will hit it harder than the launcher: Wi-Fi at sixteen objects on
240x135 is not a page but a set of pages, so that screen is drawn on the Cardputer first, because a page that works on
the smallest panel works on the others and the reverse is how a page gets drawn three times.

## Two layout rules the pages are built by

A page is laid out from its footer up. The rows that take a press sit flush above the footer and the list gets
whatever height is left between the head and them, because a page laid out from the top down lets the list take the
panel and draws the press rows below the footer, which is a row nobody can see. The BLE page did exactly that on the
Cardputer before this rule.

Row boxes grow to fill the panel; the type does not. A panel taller than the rows need gives the extra height to the
boxes, so the page ends where the sheet's page ends instead of leaving a blank band under the last row, and the words
stay the size they were drawn at. This is the same law as the paragraph above, applied inside a page rather than
across pages.

## Where the tree deviates, and why

One line each. A screen that cannot be drawn exactly as the sheet draws it says so here, with the reason, rather
than changing the drawing quietly.

- **07 BLE advertisers, the count on a 135 px panel.** The sheet draws the count in a large face above the list. On
  the Cardputer that face takes the height a device row needs and leaves the page with no row at all, so there the
  count is drawn in the row's own face, on the line beside its words. Nothing on the page is smaller than the words
  around it and the page keeps a row to show; the count, the words and the rows say the same thing they say on a tall
  panel.

- **06 Wi-Fi networks found, the list's overflow bar.** The sheet draws no overflow state: its network list is
  exactly as tall as its rows. On a panel that holds fewer rows than the scan returned, the tree draws the
  standard scrollable-container bar (4 px, the dim colour, 70%, `hb_ui.c:1840-1843`), in AUTO mode so it appears
  only when the list really holds more than the panel shows. The bar is the tree's rule for a container with
  content below its box, and leaving it out would be a page that hides that there is more. Nothing else on the
  page moves, and the header's "N NETWORKS" stays the count.
