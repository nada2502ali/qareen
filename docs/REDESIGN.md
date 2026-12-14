# Qareen: the redesign and restructuring plan

This is the plan you asked for on 9 December after you ran the simulator yourself. It is written to be
approved or corrected before any more page code lands, and every claim in it is either measured in the
tree or named as a proposal.

Two things it is not. It is not a list of bugs: those live in `docs/REGISTER.md` and the queue. It is not
a promise that the software will be finished: section 6 says what cannot be proved until a board is in
your hand, and it says it in the step that needs the board.

## 1. What you asked for, and where the code stands

Your words on 9 December, after the simulator: too complicated, no way out of Wi-Fi back to the main menu
without a reset, the side bar unreachable, the intro splash never appearing, and the whole look wrong. The
instruction was a full redesign and restructuring, then later, on the same day: copy the MK Signal system
with Qareen's identity, drawn icons and no emoji, plain English on the glass.

Since then the work has gone into three things: the approved sheet, now at 35 screens at the real 170x320
(the start-up check, 4 launcher pages, 18 app pages, 12 planned); the gate set, the commands listed in `docs/GATES.md`, which check what the tree draws
rather than what it says; and the copy, so a screen says what the device does in words you do not have to
be an engineer to read.

Where the code is today, at main `825c21b2`, measured by the sheet comparator:

| what | count |
| --- | --- |
| screens that match the sheet | 0 |
| screens that exist and differ | 22 |
| screens the tree has no page for | 12 |

That first row is the honest headline: no page in the tree matches the approved drawing yet. The rest of
this plan is about closing that gap in an order that does not have to be redone.

Your complaint about the way out deserves its own paragraph, because the measurement does not say what a
reader would expect and it changes what the plan has to do. The back-path audit (`check_back_path.py`, 85 app
frames, 16 apps on five boards, drawn at this commit) reports: **every application page draws exactly one back
control**, and on 84 of 85 frames that control is inside the group the dial moves through. The one exception is
the recon page on t-deck, t-embed, t-embed-cc1101 and t-display-s3, where the shell's back is the strip chevron,
a control registered for clicks only, and those boards have no pointer, so the dial cannot press it and HOLD is
the path. That is Q638, it is named by the gate, and it is one widget.

So the tree is not missing an exit on twelve pages. What it is missing is the shape: every page's exit is drawn
in the old application header rather than in the sheet's footer cell, so it does not look like the drawing and
the gesture is not named where a person looks for it. And the hold that would leave a page is refused while a
lock is set, which is the sheet's own design (the lock overlay is the documented exception and the screen has to
say so), not a defect in the pages. The plan below therefore does not add exits: it moves the exit that exists
into the footer, fixes the one page whose control the dial cannot reach, and makes every page say what leaves it.

## 2. What the software becomes

### 2.1 One page shape

Every page is the same three bands, drawn from the same code:

- **the head**: where you are in one line (QAREEN > RADIO > WI-FI), the page's name under it, and a
  position where the page has pages (1/4).
- **the body**: what the page is about. Rows with a name, a line under the name and a value at the right
  edge; or an instrument, where the page has one; or a list that scrolls, when it has more rows than the
  panel.
- **the footer**: three cells. The left cell names the gesture that leaves the page. The middle names the
  one press the page has. The right names what a turn does.

Everything the page can draw comes from that grammar, and the grammar is written once. A page supplies
words and rows; it does not draw its own head, its own footer or its own borders.

The application box goes: the chevron and the app's name in the corner, the bordered panel, the UNPROVEN
chip, the NOTHING SEEN line, the action bar along the top and the activity strip along the bottom. Those
were the old chrome, they are what made the software look like four different programs, and every one of
them is replaced by a band of the page.

### 2.2 Getting around

- **The launcher** is four pages of four tiles, in the order the app registry lists them, with the page's
  position and the app count on it. A turn moves to the next page, a press opens the focused tile, and the
  last page's turn goes back to the first.
- **Every page has one exit, and it is the same gesture everywhere.** The footer's left cell says what it
  is on the board you are holding: HOLD BACK where there is a knob, ESC BACK where there is a keyboard,
  and NO BACK where there is neither, in which case the page must draw a row that leaves it.
- **The exit is the same on every page, and it is the sheet's footer cell.** Today every page has one back
  control, but it is drawn in the old application header, so the gesture is not where the drawing puts it and
  the word depends on the board rather than on the page. The plan moves it to the footer's left cell, which
  already knows the board's gesture, and keeps the gate that proves each page draws one and that the dial can
  reach it.
- **The lock is the one documented exception, and the screen says so.** The hold does nothing while a PIN is
  set, by design; the lock overlay is the only page that owns the press. What the plan adds is not a change to
  that rule but the sentence on the glass that tells a person the rule exists.
- **Wi-Fi, as the worked example**, because it is the page you named: list of networks, a press on one,
  password entry, connecting, the result. Hold at the password goes back to the list, hold at the list
  goes to the launcher, and hold during connecting stops the app and returns to the launcher. No state in that path loses the
  way out, and the same is true of every page with more than one state.
- **The side bar is already gone.** It was five icons that took no presses and did nothing; the launcher
  has no rail and neither does the sheet. If a page needs a category, it says so in the head's first line.

### 2.3 The input model

The device has one knob. What each gesture does, on every page:

| gesture | what it does | where the page says so |
| --- | --- | --- |
| turn | moves the ring to the next row, or to the next launcher page | the footer's right cell: TURN, TURN PAGE 2 |
| press | acts on the focused row, once | the footer's middle cell: PRESS OPEN, PRESS SET, PRESS POLL |
| hold, 800 ms | leaves the page, one step back | the footer's left cell: HOLD BACK |
| hold, while a field has focus | does nothing: the field owns the press | the field itself, which shows it is being typed into |

**The hold's number, and why it is 800 and not 600.** Two numbers exist in this project and they are not the
same fact. The input driver reports its own long press at 600 ms. The sheet asks for 800 ms, and gives its
reason in its own words: a widget using the driver's event would otherwise fire on the same tick as the back,
and which of the two won would depend on delivery order rather than on a decision. The firmware's
`HB_HOLD_MS` is 800 (`hb_hold.h:23`), so the tree and the sheet already agree. Nothing moves here, and the
reason is recorded so that the next person to see 600 in the driver does not "fix" it back.

Two things the plan settles rather than leaves open:

- **The button on pin 6.** The board has a button on GPIO 6 (SW3). The firmware has never read it, no page
  mentions it, and the pin page correctly lists that pin as claimed by the board rather than free. Proposal:
  wire it as a second back, which is what Bruce does with the same pin, and until it is measured on a board
  no page and no document claims it. A button that is drawn but not read is the same defect as a number
  with no source.
- **Boards with a keyboard** (T-Deck, Cardputer) keep the same three gestures: the arrows are the turn, the
  key that sends Enter is the press, ESC is the back. The page does not branch: it asks the board what its
  input is and draws the word.

### 2.4 What a page may claim

One rule, and it is the one the whole project is judged by: a page draws no number, state or capability the
code cannot back. Where the tree cannot do the thing, the page says so in a sentence and offers no press
for it. The claims register is how the rule is kept honest at scale: every capability the device asserts is
a row with its evidence, and a row that cannot name its evidence is refused.

This rule is why the redesign is slower than a coat of paint. A page that is redrawn to the sheet must also
be able to say what it does, and several of the sheet's pages exist to say that the device cannot do
something yet.

## 3. What gets deleted or merged rather than rebuilt

| what | what happens | why |
| --- | --- | --- |
| the application box (chevron, name, bordered panel, UNPROVEN chip, NOTHING SEEN) | deleted | the sheet's head says where you are, once, and the panel is what made four pages look like four programs |
| the app action bar and the activity strip | deleted | they were the top and bottom of the old chrome; the footer carries the one press a page has, and a page with two bars has two places to look |
| the second settings surface | merged | there are two today: the Settings tile opens a short preferences page, and the settings screen behind it holds the permission mask, the management surface and the system facts. One tile, one page |
| the BACK rows on pages whose footer names the gesture | deleted | the footer already says HOLD BACK; a row that does the same thing is the gesture named twice, and on a 170 px panel it costs a whole row |
| the two footer shapes | merged into one | one footer draws the exit cell live and marks it as the page's back; the other did not, and pages disagreed about whether their exit worked |
| the planned "About" screen and the firmware row in Settings | kept as two, decided | the row is the fact where a person looks for it; the page is the whole build, the profile and the board. They say different things and both are cheap |
| the planned "Claims register" screen and the capabilities page the tree already has | merged | both read the same claims header; one page, paged, with the count on it |
| the pillar rail | already deleted | it was five icons that took no presses |

Nothing else is deleted. All sixteen apps keep a page: every tile in the sheet's launcher has a screen
behind it, and the twelve planned screens are additions, not replacements.

## 4. The order of work

Each step names what it depends on and how it is proved. A step is finished when its proof runs green,
not when the pages look right in a screenshot.

**Step 0. The page template.** The head, the body region, the footer and the row primitives, written once
and used by every page. Built and measured on one page, on the branch `ui/sheet-page-template` at
`9c0d4624`, and it landed on main at `ef87d528`, where the sweep reads 350 frames, 0 failed on the five boards
that have a panel. The rule it failed before it landed was T3, the cut label: the body's height was rounded to a
row pitch, the settings page's cards are three heights, so the fold cut a row on three boards. The body now ends
on its last whole child, measured, and the twelve frames are green.
*Depends on* nothing. *Proved by* the render sweep on five boards and the sheet comparator on the one page.

**Step 1. The app pages, converted.** The sixteen app pages become fills against the template: which rows,
which words, which instrument. This is the bulk of the drawing work and it is mechanical once step 0 holds.
*Depends on* step 0. *Proved by* the comparator per screen, and the sweep's layout and copy checks.

**Step 2. The exit, moved to where the drawing puts it.** Every page declares its back, the footer draws it
and names the board's gesture, and the recon page's chevron becomes a control the dial can reach (Q638).
The lock keeps the press, as the sheet designs it, and the lock page gains the sentence that says so.
*Depends on* step 1 only for the pages it names. *Proved by* the back-path audit that already exists
(`check_back_path.py`, 85 frames, one control per page, reachable on all but the named exception), which is
why this step adds no new gate.

**Step 3. The planned screens that need something behind them.** Twelve screens exist in the sheet and not
in the tree: trust a key, a different key, the permit, the logbook, who may write, wrong PIN, is the
software untouched, radio busy, board and modules, about, the claims register, the confirm and stopped
pages. Some are drawing over facts the tree already holds and land with step 1. The rest need a store
behind them: a trust list, a permit, a logbook. Those are the only places this plan adds capability rather
than shape, and each is its own step with its own evidence.
*Depends on* step 0 and, for the security screens, on your answer to question 4 below.

**Step 4. The board.** Everything above can be proved on a desk. The knob's press, the CC1101, the panel's
real refresh, the battery reading and the card cannot. That step is written as a list of measurements with
what each one is allowed to change if it comes back different.

What the gate set can prove, and what it cannot: its commands draw every page on five boards, compare
each to the sheet, check the words, the layout, the back control and the teardown rule, and refuse a page
that claims what the tree does not hold. The count moves whenever a gate lands, so it is not written
here: read it from `docs/GATES.md`, which is the list itself. None of them can prove a press on a real knob. Any plan that
promises otherwise is promising a check the set cannot make.

## 5. Where the sheet and the tree disagree today, and which one moves

The rule, applied per screen and recorded per screen:

- the tree moves where the sheet is right about the shape: the head, the footer, the rows, the order of
  what a page says;
- the sheet moves where it names something the tree does not have: the page draws what the tree has, the
  drawing is corrected to it, and the missing thing becomes a row in the register so it is not lost;
- a difference that is neither is named in the sheet's own data with the reason, and the check reads the
  names rather than a percentage.

Five corrections have gone into the sheet so far: the footer glyphs it drew on every cell, the status
time, the type sizes where the real face is larger than the mock, the lit fill on a switch row, and the
settings rows that named four controls the firmware does not have. That is a healthy rate, not a worrying
one, and if a sixth turns up on the same screen it means that screen was drawn at a different fidelity from
the one we are holding it to, which is worth knowing before eleven pages are converted against it.

The disagreements that remain are the twelve missing screens and the twenty-two that differ. The sheet is
the target for both, with the corrections above as the exceptions.

## 6. What I need from you

1. **Approve this plan, or name what changes in it.** Nothing in it adds scope: every step is work you
   already ordered.
2. **Is a T-Embed CC1101 in your hand?** Instinct asked on 10 December and the answer is still open. Step 4
   is the only step that cannot start without it, and three of the register's open rows are waiting on the
   same answer.
3. **The queue's ten band-2 items** need one yes or no each; they are the ones that change what the software
   does rather than how it looks, and they are listed in `docs/PLAN/QUEUE.md`.
4. **The security screens (trust a key, the permit, the logbook, who may write):** in this release, or
   after the sixteen pages are converted? Both orders are defensible; the second gets you a device that
   looks right sooner, the first gets the security model in before the pages are frozen.

## 7. What this plan does not promise

It does not promise that the software is finished, and it does not give a percentage: the comparator's
counts move as pages land and a percentage would be a number with no source. It does not promise a gate
that the gate set cannot make. It does not claim anything about the hardware, because nothing in this tree
has ever run on a board.

## Order, decided 2026-12-14 (owner-delegated)

1. **The sixteen page conversions first.** Then the security screens, then the queue. A security
   screen built before the pages it reports on would describe a system still changing shape under it.
2. **The ten band-2 items stay closed until the sixteen are done.** Each is judged then against the
   owner's standing rule - improve what exists before adding. The exception: anything that turns out
   to be a defect rather than an addition is pulled forward and fixed when it is found, because a
   defect is not an addition.

Both are the kind of decision delegated for this plan; neither is put to the owner.

## The terminal, decided by the owner 2026-12-14 ("تمام نفز" - execute)

The design was read and approved, and these four are decisions rather than proposals:

1. **A hardware handle on the radio before any radio command opens.** The cost is every radio caller,
   not only the terminal, and that cost is accepted: a code check can be stepped over, a handle cannot.
2. **The broken-chain rule with its exception, as written:** lock and cancel may run unrecorded,
   nothing else may.
3. **The first six commands, all six** - not a subset.
4. **A grant command never exists.** Not later, not behind a flag, not as an admin path.

Queue position: behind the notice frame and the gate, ahead of the graph instrument fixes. The console
is the surface the owner named as the one he is afraid of, and the gate is what protects the pages that
follow it. The first command set still comes back to him for review before any of it is implemented:
he approved the design, not the code.

The document is at https://files.instinct.com/uzhnisb85ev1-a-terminal-that-cannot-skip-the and it is
his; the writer agent that produced it is expiring, so a section that needs changing is changed here
in the plan rather than in that conversation.
