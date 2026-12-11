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

- **08 The 433 band, the back control.** The sheet puts back in the head as a pill (HOLD = BACK) and draws no BACK
  row on this screen, because the page has nothing to press. A page that covers the app's own chrome also covers the
  header's chevron, so on a tall panel the tree draws the sheet's own BACK row flush above the footer and declares it,
  the way the BLE page does. On a 135 px panel the strip's chevron survives the same hide and is the page's one
  control, so no row is drawn there and the frame keeps the height.

- **08 The 433 band, the frame on a 135 px panel.** The head, the boundary line, the peak, the row and the footer
  leave about 30 px of the Cardputer for the frame. The frame, its border, the dashed threshold rule at 34% and the
  words NO TRACE are drawn there; the gridlines and the second line under NO TRACE ("NOTHING WAS MEASURED") are not,
  because they would have to be set smaller or drawn on top of each other. The band caption stays. Nothing is smaller
  than the words around it, and the frame still says that nothing was measured.

- **08 The 433 band, the boundary line on a narrow panel.** "MODULE DETECTED - NO RECEIVE PATH IN THIS BUILD" is
  wider than a 170 px panel at the sheet's face, so it is set on two lines at its own dash rather than clipped at the
  glass. Every word stays and no face is reduced.

- **08 The 433 band, the footer's third cell.** The sheet's footer reads TURN TUNE. Nothing in the tree tunes a
  frequency yet, so the cell reads TURN NONE, the sheet's own word for an absent action. The first two cells are the
  sheet's own: END = BACK, NO RECEIVE.

- **09 Tuned to 433, the label and the line under it.** The sheet labels the gauge TUNED HERE. Nothing in the tree has
  ever set the part - hb_hal.h offers hb_hal_subghz_present() and hb_hal_subghz_status() and no call that tunes - so
  the label reads SET HERE and the line under the gauge reads NOT TUNED - THE PART HAS NOT BEEN SET, the same voice
  page one uses for the trace it has not got. When a tune call exists the label becomes TUNED HERE and the line goes.

- **09 Tuned to 433, the country row.** The sheet draws COUNTRY | EGYPT - 433 MHz. The tree carries no country source
  and no band table, so the row reads COUNTRY | -- and is read-only: a value with nothing behind it is a regulatory
  claim on the one page whose job is not to claim things. When a band table exists in the firmware the row fills
  itself from it and nobody has to remember to come back.

- **09 Tuned to 433, the gauge on a 135 px panel.** The boundary line, two setting rows and the footer leave about
  twenty pixels between them on the Cardputer, so there the band is not drawn at all: the number is set on one line
  with NOT TUNED beside it. Nothing is smaller than the words around it, and the number still says it was set and not
  measured.

- **08 and 09, the footer's turn cell.** The sheet's right cell reads TURN TUNE on both pages. Nothing in the tree sets
  the part, so a turn does not tune: it moves the ring, and on these two pages it moves between them. Both footers
  read TURN MOVE, because a footer is read as instructions and TURN TUNE would instruct a tune the firmware cannot do.

- **09 The 433 gauge, the title.** The sheet titles the page TUNED TO 433, and the page's own line under the gauge
  says the part has not been set. A title is the largest claim on the glass, so it names the page instead of asserting
  a state: THE 433 GAUGE, the way page one is THE 433 BAND. When a tune call exists the title can go back.

- **10 NFC reader, the poll row.** The sheet draws TAG POLL IS NOT IMPLEMENTED / THE POLL ERRORS - NO TAG IS READ. That
  was true when the sheet was drawn and is not true now: hb_hal_nfc_poll() sends InListPassiveTarget and parses the
  answer (hb_pn532.c), so the row reads TAG POLL / WRITTEN - NEVER RUN ON A READER, which is what claim row C14 says.
  No card is drawn and none is claimed, because nothing in this tree has run the poll against a reader.

- **10 NFC reader, the press.** The sheet's footer now reads PRESS POLL, and the page's refusal row with it: the poll
  is written - it sends the command and reads the answer, and the code separates an empty field, a reader that did not
  answer and a frame that was not the answer - but no card has answered one on a board, so the row says written and not
  measured. It used to say the poll was not implemented over a detail line saying the poll answered, which was both a
  contradiction and stale: the poll errored unconditionally when the sheet was drawn. Every answer the page can give has
  a sentence: a card read with its UID, an empty field, a reader that did not answer, a board with no part.

- **10 NFC reader, what a short panel keeps.** The state block, the glyph and the three reference rows are placed by
  measurement, not by a board list: the word and its two sentences come first, the glyph is drawn only if what is left
  above the rows holds it, and the three rows only if it holds them too. The 135 px Cardputer keeps the state and the
  presses, and its two sentences carry the three facts the rows would have stated: the probe answered, the poll is
  written and has not run on a reader, emulation is not implemented. The 240 px panel keeps the rows and drops the
  glyph, because the word box there is 28 px and the three rows plus two presses leave 60 px for the state.

- **Every footer, the input cell.** Changed on the owner's instruction, not drawn this way: the footer's input cell
  names the input and nothing else, one word - TURN, ARROWS or NONE. The sheet spelled it TURN MOVE and TURN NONE, which
  welded a verb about what the input does onto the name of the input, and told a board with arrow keys that it had a
  knob. The verb belongs in the middle cell or the label above. The firmware follows the same rule through one helper
  (`hb_sheet_turn_word()`), so the tree and this document now say the same thing. All 35 PNGs beside this file were
  re-rendered from this source on 11 Dec 2026, at the panel's own 170 x 320, so the pictures and the source agree cell
  for cell.

- **17 Confirm and 18 Stopped, marked NOT IN THIS BUILD.** Both are drawn and neither is built, and the sheet used to
  say nothing on them while saying "NOT IN THIS BUILD" on the twelve plan screens. The tree's own terms: there is no
  REBOOT string anywhere in `components/`, no STOPPED string, and no confirm page - the only confirm in the tree is the
  lock's second PIN entry and the trust first-use sentence. `00-intro-fail` is not the stopped page either: it draws
  "STORAGE FAIL / runs on, saves nothing / switch it off and on to retry / launcher opens next", a different page with a
  different sentence. Marking them plan keeps the design intent and stops the document claiming a page the build does
  not have.

- **Every list, no BACK row.** On the owner's instruction, and it is a rule rather than a one-off: a page whose footer
  already names HOLD as the way back does not also draw a BACK row. A row that repeats a gesture the footer names is a
  row spent on nothing, and the row budget is the binding constraint on a 170 x 320 panel - removing them puts Pins,
  the densest list in the set, at eight rows and 176 px, which is exactly what Settings fits in. Seventeen rows are
  gone across the set. The exception is a board with no HOLD gesture: there the row is the only way back, so it stays
  and the footer names the row instead. The sheet is drawn for the encoder family, whose footer reads HOLD = BACK, so
  every BACK row here was redundant; the per-board case is the firmware's to draw, and it is named here rather than
  left implicit.

- **What NOT IN THIS BUILD means.** It marks what this build does not include. The unmarked screens are what the build
  is meant to include - they are the set's intent, not a claim that a page exists today. Whether a given screen exists
  right now is a separate question, answered by the comparison table against the tree and not by this page. The flag
  reads that way from today: at the time of writing, one of the unmarked screens is built to the sheet and the rest
  are still to come.

- **What a board may differ in.** The sheet is drawn once, for the encoder family, so a board that is not that family
  differs on purpose. `PER_BOARD_EXPECTED` in the source names the only three differences that are expected: the footer's
  back cell (from `BACK_WORDS[family]`), the footer's input cell (TURN, ARROWS or NONE), and the BACK row, which exists
  only on a board with no hold gesture. Everything else that differs is a mismatch. This exists so a comparison marks
  those three rather than counting them red on every keypad board.
