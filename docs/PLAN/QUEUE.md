# The queue

**Which question this answers:** what to do next, and why in that order. The roadmap is this queue, which is the only ordering the repository holds: the plan documents it was written from were his working notes and left the repository in `6a37803f`.

84 items: 46 closed, 1 partly done, 37 open, counted from the **State:** line on each item below, at 6f5cd5ff.

Register: generated from the ledger under `docs/AUDIT` by `gen_register.py`, and `check_register.py` refuses a hand
edit to it. Its counts are the ledger's and are not these. The two sets are different things and are not added
together - the queue is planned work, the register is defects, and one piece of work can be both an item and a row
(item 11b was Q357). This header is derived from the item lines and a check fails the build when it drifts.

The numbering is stable and the order is not: DECISIONS.md, GATES.md and the code cite items by number, so a reader
who finds a comment citing item 26 has to find item 26 here. Blocks move to keep the order monotone; the numbers
never change.

# The queue: what the firmware needs next, in the order it should be done

**The defence track is hardware-bound, and the wall is a board.** Measured on 2027-01-02: A10 SUB-GHZ WATCH and A11 JAM WATCH both read the CC1101, and the tree can ask that part one question - its VERSION register - because no register write exists (`docs/DESIGN/subghz-watch.md`, `docs/DESIGN/jam-watch.md`, item 82). A12 ULTRASONIC WATCH needs a microphone field in the board schema, a capture path and an FFT, none of which exist, and its own condition is a capsule measurement on a real board (`docs/DESIGN/ultrasonic-watch.md`). A8's BLE half waits on a board for the same reason (item 81). So four of the survey's twelve defence modules are stopped by hardware and not by effort: the arithmetic that can be proved here is held as patches (A10's at item 82), and the next shipping item is the SD card and terminal work, which needs no radio at all.

## Added 2026-12-13, behind the sheet work

The item added here is now in the numbered list at 77, so the header counts it and the order check reads it.

## Added 2026-12-11, behind the sheet work

The two items added here are now in the numbered list at 75 and 76, for the same reason.

Two items that Q732 turned from a hole into a plan. Neither jumps the sheet loop; they are here so they have a size and an
order rather than being rediscovered.

## The queue

Tags: `tree` = closes with the tree alone. `him` = needs his decision before the work can land. `card` = needs a
physical board. An item can carry two.

### Band 1: this week, tree only

**1. A gate that refuses a zero-byte source file.** `tree` **Done at `5ae318e`.** **State:** closed @ 5ae318e.
Landed as `host/tests/check_empty.py` behind `make empty`, called first in `sweep.sh`, seen red on a planted zero-byte
file under `components/qareen` and green when it was removed, and green with the same file under `components/lvgl`,
which proves the exclusion is by path. The justification below is why it exists and it stands as written.
A write into the tree, by a person or a probe or a script, can break the build with a file git cannot show: a
zero-byte header whose name shadows a real one makes the failure read as a defect in code nobody touched. That is
what happened to the auditor's copy of the tree: its own probe created an empty `interfaces/hb_log.h` while testing a
staleness check, the build in that copy failed, and the failure was reported as the tree's defect, where the archive
has no zero-byte file and removing that one gives 20 of 20 green. A rule in the gate that walks `components/qareen`
and fails on a zero-byte `.c` or `.h`, next to the warn and codes gates, turns that into a named error in one line.
It fixes nothing today; it is a guard against a state the tree itself cannot see.
*Why here:* every item below is measured by a gate, and a gate that cannot see an empty file is the failure that makes
the others invisible. A check that cannot fail is the defect one level down, and a gate never seen to go red has not
been shown to work. Late cost: the next file left behind by a probe costs an argument about whose defect it is.
**2. The record's identity: a unit id, and a case id that is unique per engagement.** `tree` **State:** closed @ e1e7703.
No record carries a unit id, and the case name and assessment id are effectively constant on every unit, so two
units' case files cannot be told apart and a record cannot be attributed to the device that wrote it.
*Why here:* it is the cheapest part of the trust gap and it makes every later record claim checkable. Late cost:
every case file written before it is un-attributable, and the station's provisioning record has nothing to match
a physical unit to.
**3. A record for every refusal and every failed write.** `tree` **State:** closed @ ec5023e.
Refusals inside the gate are written down; a target refused for being outside the authorised network is not, and a
record that does not fit is discarded silently while the action is still allowed.
**Q449 at `916f1f1` made the drop loud and left the mapping where no host check compiles it.** The builder is
host-compiled and tested, but the mapping that fills its struct - `observed = proof && proof->proved`,
`effect_ran = (result == HB_OK)`, and the token, operator, mode and clock reads - sits inside
`#ifndef HB_HOST_BUILD` in `hb_effect.c`, in `write_record` itself, which is device-only from line 67 to the end of
the function. A host test can prove the builder formats what it is handed; nothing on the host compiles the code
that decides what it is handed, so a claim about what the record says is still a claim about a block no host test
builds. The fix is the shape the builder already got: lift the mapping into a function the host compiles and test it
against a proof and a result, and leave only the sink (`hb_evidence_write`) device-only, with the header saying so
the way `hb_effect.h:69` already does.
**His sequencing (18:21 today): boot, then the port, then this.** It does not jump the top of band 1; the note is
here so the two clauses do not get lost the way Q434 closed and Q435 closed did.
*Why here:* the case file's honesty is the product. Late cost: the more surfaces land before it, the more places
learn to fail silently and have to be found again.
**Partial work, and where it lives:** an earlier pass at the screen half - a "Chain records" row on the mission
screen reading "N written, M FAILED" from `hb_effect_record_stats()` - was kept as stash `q219` (`dc23f5d`). An
unapplied stash is a third state that nothing checks, so it was turned into a patch and dropped - and that patch was a
working note, so it is not in the repository either (`6a37803f`). It was a start on the display only: the counting
and the record itself are not written. When this item reaches that screen, the work is written again as a commit or
recorded as not done with the reason - the decision is what this item carries, not a file.
**4. Something on the device reads every field it writes.** `tree` **State:** closed @ 9952795.
The general rule behind Q302 closed: a field with no reader is a field that stops meaning what its name says and nothing
notices. The fix is a test that reads each field the writer writes and fails when one has no reader.
*Why here:* it is the rule that keeps items 3 and 4 from decaying, and it is the same shape as the gate rule that
made this morning's fixes stick. Late cost: every new record field is a new silent field.
**5. Verify the chain where a record is written or a case is opened.** `tree` **State:** closed @ 2246371.
The chain is written for every record and checked only when someone types the console command: `hb_evidence_verify`
has one caller, in `hb_console.c`, and nothing verifies it on the write path or when a case is opened. The evaluation
calls this the sharpest instance of the device's trust mechanisms being its least exercised part: a chain nobody
checks is a claim, not a control.
*Why here:* it is under a day, and it is the same claim family as items 2 to 4 - the device says it wrote a chain, so
something on the device has to refuse when the chain is wrong. Late cost: every case written before it is a case the
device never told anyone was broken.
**5a. A token's lifetime had no maximum, and its span arithmetic wrapped.** `tree` **Done at this commit.** **State:** closed @ c004bf8.
`not_after` is a raw int64 out of the signed blob. `hb_token_verify` bounded it from below and from the expired
side, and `hb_token.h`'s own rule that a wall token must carry a window did not bound the window - a rule with
no enforcement. The auditor minted it live: minutes=307445734561824 gave a 5.8e11-year scope, and two minutes
more wrapped the same product to an 8.4-second one. It failed safe - the scope died and every effect refused -
but the device printed "authorised by token" while nothing worked.
Closed with `HB_TOKEN_MAX_WINDOW_S` (seven days, with the reason next to it), refused at verify for both the
window length and the remaining lifetime, clamped again where the span is used so neither the multiplication
nor the addition can wrap, a ceiling in the minter so an operator learns it at mint time, and five test cases
including the auditor's two numbers and the exact boundary in both directions.
*Why here:* it is an error-class defect in the row where the device decides what it will accept, and it sits
after the chain rows because it protects a claim rather than making later work cheaper. Numbered by letter so
the rest of the queue keeps its numbers.
**5b. The checkpoint format the station writes: QRCK1, read and written here.** `tree` (writer and reader); **State:** closed @ 697de35.
the key half is `card` and is blocked by a decision, below.
The checkpoint this tree writes and reads today is a 4-byte little-endian key id followed by the signature, with
no magic and no head (`hb_evidence.c:849-862`). The station's format is magic, version, key id, algorithm,
signature length, signature, head. It refuses the old shape by name and prints what it read instead, so one run
after this lands says whether the two agree. This is a format change on the evidence path, so it is error class,
not a feature: a checkpoint misread is a chain verdict that is wrong.
The station has finished its side (S1 to S4: reader, package, receipts, ledger, provisioning, device certificates,
revocation) and now waits on exactly three things from the firmware: a DS RSA-3072 key with its key id; a readback
of that key id and the protection bits; and this writer. It cannot half-close: its C13 refuses a certificate for
one label with a case from another and prints both values, and without a certificate C13 reports not run rather
than passing on the label; C14 needs a QRCK1 checkpoint signed under that key. All three or none.
**Of the three, the readback matters most and is the cheapest:** without it nobody can prove the key that was
written is the key protecting anything, and a station verifying a device it cannot interrogate is verifying a claim
rather than a state. The key and the readback sit under item 13's fuse decision; the writer does not.
**The decision this item does not make:** the key half needs a DS key, which means burning the HMAC eFuse key that
protects the DS key blob, and the standing rule is "do not burn fuses" on any real device. There is also no
`esp_ds` call anywhere in `components/` today, so the readback cannot be produced here at all. The tree half
(writer, reader, tests) lands without a device; C13 and C14 stay not-run on the station until he says a bench unit
may be burned, and that is his decision, not a defect in the station or in this item.
**The tree half landed, and the format is ours.** The station's field list recorded an order and no widths, so this
build defined the format as version 1 - magic QRCK, version, key id, algorithm, signature length, head, signature, 428
bytes, every width defined by this build with the reason for it beside the field - and the reader refuses a version or
an algorithm it does not know by name rather than parsing it. A station that already writes QRCK1 is then a different
version, not a silent disagreement, and the question to the owner is one line: does the station write this.
`hb_ckpt.c` parses both shapes; the verifier asks it which one the card holds and keeps the older shape's four
verdicts, so a card written before this change does not become unreadable; `hb_evidence_checkpoint_write` takes a
finished blob, refuses one this build cannot read, refuses when the chain on the card is not the chain this device
holds, and writes through a temporary name and a rename. 86 assertions across `test_ckpt_format` and
`test_ckpt_write`, both mutation-proved, including the round trip that is the only place the writer's and the reader's
idea of where the signature starts has to agree. **C13 and C14 stay not-run**: they need a DS RSA-3072 key with its
key id and a readback of the protection bits, which means burning a fuse, and the standing answer is no fuse burned.
*Why here:* it is error class on the evidence path, next to the token row, and it is the only thing standing
between the station's finished side and a first end-to-end run. Numbered by letter so the rest of the queue keeps
its numbers.
**Wired, on his reading (D132):** the writer's caller is the console command `checkpoint <file>`, an explicit operator action, no timer; not filed on case close because the device holds no signed blob then (the station signs). Row 17 is not settled by it: the Evidence button writes a note, not a checkpoint. Q523 closed: the writer now refuses a blob whose head is not the head this device holds for the case, red first (a blob over the wrong head was filed).
**6. A log line carrying the build hash and the boot id.** `tree` **State:** closed @ 2fef181.
The boot line carries `build <hash>[-dirty], boot <id>`. The hash is generated by `host/tests/gen_build.py` into each
build's own output directory, never checked in, and a build that cannot name its commit produces no header and no image.
`host/tests/test_boot_line.c` reads the line out of the ring and asserts it carries the compiled-in hash, the dirty flag
the build had, the boot id the same process reads, and that it fits `HB_MSG_LEN`. Red first both ways: padded past the
ring's message the three field checks fail, and a generator that swallows a missing git fails 2 of 2 gate directions.
*Why here:* every later report, from a bench session to a buyer's complaint, is worth more with it, and it costs a
line.
**7. A host test runner that links LVGL and reads widget state back.** `tree` **State:** closed @ 7a70b66.
Closed on the runner and its first customer, which is what the row asked for. `host/render` now archives the LVGL objects
it already produced (`make -s lvgl-archive`: 312 objects) and the suite runner has a `libs: lvgl` case that links it,
with a named refusal for a missing tree or archive and no skip; `host/tests/push.sh` provisions the archive before the
suites run, for the reason it provisions mbedcrypto. The display `main_render.c` built inline is now
`host/port/hb_host_display.c` with a header, so a suite and the frame harness share one initialisation.
`host/tests/test_widget_state.c` is the first suite that asserts a widget's flags: it builds the real status bar,
squeezes it, and reads the owner mark back. Red first: restoring the pre-a closed finding rule in `hb_strip_step_action` gives
3 passed, 2 failed with owner_hidden=0; the header restored, 5 passed, 0 failed. Its first version squeezed 160 px on a
320 px display, cleared before the owner step was reached, and passed under the mutation - the suite carries a reach
guard now so a squeeze that stops short fails instead of passing silently. The nine rows and two blocks the study named
are reachable, not converted: Q266 closed, Q299 closed and Q306 stay open in the register until each has its own commit.
No assertion in the tree can read a widget's visibility today: the render harness draws frames and the suites link
no LVGL, so every claim about what the glass does rests on a rendered frame or on a person looking at it. That is
why a closed finding is open - the build agent built a probe twice, the second time in its own harness mode, and the probe
answered "survived two passes" both with the fix and with the old unconditional behaviour restored, because a
status bar with room sheds nothing and the step it was watching was never reached.
*Why here:* it upgrades three of this morning's closures from frames to assertions - Q266 closed, Q299 closed and Q306 - and it is
what the GUI patterns 3, 4, 5 and 6 need (selection, marquee state, refused rows, the bar's cells with their labels
and order), and what lets a check ask where a value sits rather than what it says, which is the whole of Q307. The
rest of the morning's batch does not move: a frame proves what a person would see, which is the right evidence for a
page, but it does not prove a widget's visibility flag is what the page thinks it is. Late cost: every widget-state
claim stays a frame, and a frame cannot show a hide that changed nothing.
**8. The rule for the 135 px panel, and the fifteen cardputer pages that lose a row.** `tree` **State:** closed @ b785e75.
Fifteen cardputer frames are 22 px short of the record's three rows; Q286 closed made the page say so, which is honest and
is not fixed. At 240x135 the budget is measured: a 25 px band, an 18 px header and a 14 px footer leave 89 px of
content, which is four 20 px rows. This is a design question about the smallest panel, not a bug: the page either
declares fewer rows, or the counters row moves, or the 135 px panel gets its own grammar. Item 22 is one concrete
answer for the launcher.
**Q450 closed at `8d060b2` made the record true and left the row missing.** The scrolling body now ends on its last whole
row and the room it did not use is bottom padding inside the panel, so the page's shortfall is what the record says
it is instead of a box that claimed the region's edge - and the sweep still names 15 frames that lost something for
real, which is this item. The three answers above are untouched: nothing here gives the page a row.
*Why here:* a rule here stops the next twenty pages being twenty findings. Late cost: every screen added at 135 px
before the rule is a screen that has to be revisited.
**Where it stands at `ef17bc8`.** Study at `5faefb0` and plan at `931a7ae` with its review at `ef17bc8`, and the rule is
the third answer - the panel gets its own grammar, with the first answer allowed only under the strict form. Measured:
16 cardputer frames, every one 22 px short, twelve app pages and four scenes, and 0 on the other four boards. The review
dropped the plan's per-page declared row count in favour of reading the drawn rows off the body, and dropped the new
capacity function because `body / rh` already is the capacity and the typed number is the three in `floor_px`.
**Code step, in part, at the commit after this line.** The record carries `rows:{max,drawn,paragraph}`, both numbers read
from the arithmetic `hb_app_body_for` and `hb_app_body_fit` already do, and `check_rows.py` runs per board in the sweep
plus a `rows` gate on the self-test so it runs on a push. Two plants proved it red: a record with no `rows` field, and a
fit that can hold no row (`a row body with capacity 2 drew no row`). The first version of the checker compared drawn
against max and called drawn > max a defect; it fired on t-deck's app-logs, five rows into a nominal four, which is not a
defect - the fit counts pixels and the capacity is nominal, so the comparison was dropped and the reason is in the
checker's own docstring. The typed three in `floor_px` stopped drawing: the note said "BODY 22PX" on those 16 frames for what the fit's own
comment calls a design fact, and a body past the capacity scrolls (Q397), so nothing was lost. The number stays in the
record as the panel's capacity fact and the note is left to the three losses a person cannot reach, whose witness is the
forced-note frame the Q286 closed block asserts on every board. Closed on the rule itself - a body past the capacity scrolls, so the note is only for what a person cannot reach - and
the measurement behind it: the capacity is the body's own height divided by the row height and is in the record as `rows.max`, a page past it scrolls (Q397) so nothing is
reachable-and-lost, the record carries `rows.total` and `rows.drawn` so the scroll is a number, and the fit note no
longer draws for the shortfall - the sixteen cardputer frames that said "BODY 22PX" now draw the wifi, bluetooth and
battery glyphs the note had been displacing. On cardputer the fifteen row bodies build between 2 and 15 rows and
eleven scroll past what they drew; the four larger boards hold three rows everywhere, so the rule changes nothing
there. The first answer (a page declares fewer rows) was measured and dropped: a page cannot declare two and draw
fifteen, and a declared count would have been a second number with no truth when the two disagreed.

**Q307, the value column: closed at `d630462` (Q306).**
It was true at `89d2360` and the head is the commit that fixed it. At `d630462` the sweep asserts that every stat row
is in the page's shape and in the value column, in all three source states, on every board, and the t-embed frame
draws all eight rows stacked in one column. The auditor tried to reproduce it independently by doctoring the 33% box
into a 42 px column and five lines, and `check_layout` fired: "T2: '33%' 20,324-62,399 outside its non-scrolling
parent 20,307-149,342", rc 1. So the check does read the place. The row stays here, closed, because a queue that
quietly loses an item is how the next reader stops trusting it. It was item 9's defect seen from the other side: one
asks whether a value fits its box, the other asked where the box is.
**9. No registered string reaches the glass shortened, and the gate fails when one does.** `tree` **Done at `f05cd2f`.** **State:** closed @ f05cd2f.
Five registered strings reach the glass shortened today: Defense.., System.., Mission.., CREDENTIAL.., and QR-0A1B..
in the status band. One word is spelled UNPROV on the small panels and UNPROVEN at 800x480. And `check_layout.py`
passed 66 of 66 with all of that on screen, because E3 and E5 both say "a row" and a tile is not a row: a Defense
Center paragraph that needs 135 px sat on 89 px of content and nothing failed. The gate comes first and has to read
the object's own box, not the row it sits in; aliases and shorter words come second, once the gate can see.
**Measured at `8d060b2`.** The gate half is now measured: the 27 frames `check_layout` failed on the pre-fix tree
pass on Q450 closed, and each of them was a label whose box ran past its body's bottom edge - the gate read the object's
own box, not the row it sits in. The string half is down to one text: over all 230 distinct frames the sweep
captures, exactly one is drawn shortened, the boot band's `0.4.0-dev  t-embed-cc1101` on the five t-embed-cc1101
intro frames (135 px of text in a 155 px box). The five strings named above are gone from the glass and no board
spells UNPROV.
**Decision (his, 17:53 today): the band carries the version alone, and the board tag lives on Settings, which
already names BOARD/PROFILE. Not an alias** - a board id shortened to fit a band is the same defect as a label
shortened to fit a row, one level up. The State line stays open until the identity packet lands that line as
version-only, and it closes in the packet's commit rather than in a patch of its own, because the boot screen is
what the packet is reworking.
*Why here:* it sits next to item 1 because it is the same argument, a check that asks what a value says and not
whether it fits is a check that cannot fail, and it is the one item in this band that the GUI session and the audit
both point at. Q307, the value-column row kept closed below, was the same defect from the other side. Late cost: every new string on
every new page is a silent shortening until the gate exists.
**9a. Two radio owners on one band, because the glyphs never read the owner (C04).** `tree` **Done on a reading at `b7ccb957`: the subject is gone.** **State:** closed @ b7ccb957.
`hb_widgets.c:730-731` colours the Wi-Fi and BLE glyphs from `st->wifi_up` and `st->bt_up` and never from the owner,
so a band holding `monitor` draws the BLE glyph lit beside it, and a band holding `ble` keeps the Wi-Fi glyph lit. The
research sweep found both directions: four frames of 88 (`t-deck/03-defense-center`, `t-deck/10-csi-motion`,
`big/03-defense-center`, `big/10-csi-motion`) and the mirror case, which diffs to a 49x10 px box at the owner-word slot
and nothing else. `owner` and `hb_hal_radio_mode()` are already in scope at `:703`.
The fix is one conditional: when an owner holds the radio, dim the non-owning glyph to `HB_C_DISABLED`. No layout
change. **It closes one of two wrong frames, and the row has to say which.** With the fixture set, t-deck draws the
owner word beside two lit glyphs - that is the frame the conditional fixes. On the three 170x320 boards the fit
hides both glyphs, so the frame names an owner and draws no glyph at all: a different wrong frame, on three of the
six boards, that this conditional does not touch. "Q350 fixed" would otherwise be true of one board and false of
three, so the row stays open on the small panels until the owner indicator lands there (item 31). The register row stays worded "no screen names two owners" until this lands - it does not close on the
stronger sentence, because the owner mark itself is hidden whenever nothing holds the radio, so a held frame and an
idle frame are otherwise indistinguishable at a glance.
*Why here:* it is a screen that says something untrue about the radio, it is one conditional, and it is what makes
the C04 row provable rather than weaker-worded.

*Closed 2026-12-12 on a reading, not on the conditional.* The item's subject does not exist in this tree: the two radio
glyphs were removed from the status bar, and the bar's own shed table says so in its comment - "at 13 px a 24 px icon
cannot draw, and the sheet's strip does not carry them. Which module holds the 2.4 GHz radio is still said here, by the
owner's mark". Read from frames drawn at `b7ccb957` with the provisioned fixture: `t-deck/03-defense-center` and
`t-deck/10-csi-motion` both carry `monitor` in the strip as the owner mark and no glyph beside it, so the frame this item
described - an owner word beside two lit glyphs - cannot be drawn. What the item was right about survives as a different
frame: on the three 170x320 boards the fit hides the owner mark, so a held radio draws no owner at all, and that is item
31's ground, not a conditional here. The register row's wording is unchanged by this and stays open on that sentence.
**9b. One way for a refusal to reach the glass, because three paths drop it (Q351, Q352, and Q353 closed's sibling).** **State:** closed @ 820b3e6d - Q354 closed on it.
`tree`, and the shape is `him`
Three paths decide something and tell nobody:
- `app_defense.c:141-145` logs "radio busy: <owner>" and returns. On t-embed and cardputer the band carries no owner
  word, so a refused START is completely silent and reads as a dead button (Q351).
- `app_wifi.c:100-105` logs, sets `s_dirty`, clears `s_busy`: the spinner stops and the list refreshes, and the reason
  appears nowhere (Q351).
- `app_mission.c:107` logs `hb_scope_last_refusal()` and calls `render()`, but that function has exactly one reader in
  the whole tree, that log line, so the page redraws unchanged. An operator installing a bad token is told nothing on
  the one screen where "signature does not verify" is the message they need (Q352).
A refusal the operator cannot see is not a refusal, it is a log entry. The shape he asked for is one mechanism, not
three: a single way for a refusal to reach the glass that every app uses, appearing on the two small panels or it does
not count as a fix. The work before any code is the option and its width cost on a 170x320 band - a drawn refusal
line in the band, or a one-line notice on the page - and which panels can carry it at all. Neither is chosen here.
**Q354 is the row this item answers, and the audit's count is 12 refusals with 5 silent cells.** The pattern, in the
words he asked for, is: *the surfaces that tell their client are the ones whose caller is a machine; where the caller
is a person holding the device, the refusal is a log line.* Two more call sites the mechanism has to reach:
- `screen_settings.c:53-59` - a tap that fails for any of four reasons moves nothing and says nothing, on the screen
  an operator opens to turn the radio on, and the transfer toggle goes through the same function. This one comes
  first: it is the worst of the set and it is on the settings screen, not an app.
- `hb_netmgr_effect_ap_on:183` discards the cause. The network code knows why and the collapse throws it away before
  any surface can see it, so **a refusal whose reason is destroyed in transit cannot be fixed at the surface: that
  half is a code change, not a message.** Recorded that way so nobody tries to solve it with a string.
- `hb_console.c:289-294` - `unlock <pin>` prints "refused: that is not the PIN (or the lockout is running)",
  which conflates two different states. The wait is already computable (`hb_lock_wait_s()` returns the remaining
  seconds), so the fix is to print which: wrong PIN, or locked out for N more seconds.
- `hb_console.c` `console_write_effect` - a body that fails prints `"<name>: failed (<code>)"`, so `scope <file>`
  with a bad token prints a number while `hb_scope_last_refusal()` holds the sentence ("signature does not
  verify") and the record's proof carries it. The reason exists and does not reach the operator.
The mechanism has to reach every call site on Q354's list, and the list goes in this item before any code.
*Why here:* it is the same defect as 9a from the other side - the screen not saying what the device decided - and it
is three call sites of one missing mechanism rather than three fixes.
**How it closed.** Every call site on the list answers on the glass, and each answer is held by something that can
fail: the settings notice (frames 07-settings-refused and 08-settings-notice-gone at scroll 900 on both small boards,
check_applayer's note case with its no-press control), the wifi footer (check_applayer's footer case with its radio-free
control, scene 02-wifi-refused), the mission page's six refusal pages (05-refuse-*), the defense page's refusal
(check_hooks fails a bare code), the console's two unlock states and the sentence a failed body prints
(test_console_gate, 36 checks, each proved red on the old code first), and the netmgr's two codes with the access point
given back (test_netmgr_ap, 6 checks, three of them failing on the old branch). Q837 carries the one thing the item
asked for that is still half held: the console's failure line prints the proof or the name and does not say which.

**10. One Back, always visible, always the same (GUI pattern 6).** `tree` **State:** closed @ 4985099.
**Closed at `4985099`.** The reference's "last cell" is a placement clause and this document's framing of pattern 6
is a clarity rule, so the control stayed where the tree already had it: row one of the header, top left, on the four
panels that have a header band. The 240x135 panel has no band (`HDR_NONE` below 200 px), the header's control there is
built inside a zero-height row and is not on the glass, and `hb_ui_back()` has one caller - that control - so that
panel had no way off an app page but Home. It now carries the control at the left end of the status row, the only
chrome every page of that panel carries, paid out of the row's left pad. The record carries `back:{count,where}`;
`check_back.py` asserts one visible control per application frame and one place per board, and the `back` gate runs
its self-test. Sweep 275 frames, 0 failed (skip safe-s3); 30 application frames with one control on each of five
boards, 18 non-application frames each; both plants red at 13 application frames with 0. The amendment to pattern 6 is
in `docs/UI/REFERENCE-CHECKS.md`. Mission's first-use refusal cell no longer says BACK.
No app adds a `BACK` cell; the only `BACK` string in the tree is a launcher tile action, and back today is the
physical key (encoder press, trackball Esc, keyboard backspace, all mapped to `HB_KEY_BACK` in `hb_hal_input.c`).
The reference makes this its completion gate for every screen: a screen where Back is not the last cell is not
done.
*Why here:* it changes the action bar, and the body is sized from the bar's measured height (D93, D96). Every
other screen pattern measured before it would be measured against a bar that is about to change. Late cost: the
other nine patterns get measured twice.
**11. The effects the gate only pretends to decide.** `tree` **State:** closed @ 79c75ec.
**Where it stands at `57f3f09`.** Study at `57f3f09` re-derived the row's inventory and one of its four findings is
closed: `CARD_WRITE` is gated on the web path (`hb_web.c:231`, Q353 closed landed after this row was written) and its outcome
record names the authority. Of the three left, none is an ungated capability - `RADIO_TX` maps to `C13`, which the
register declares refused; `IR_TX` maps to `C15`, which the register declares a stub; `ERASE` names no claim at all.
So the row is an enum and a gate header that claim to decide twelve effects when three of them are effects the product
has decided not to perform.
**The reading taken.** The gate decides effects whose content or target comes from an
authority outside the device; the device's own record-keeping writes (log, evidence, store, baseline) are not effects,
because gating them would make the device unable to write the record that allowed the write. `CARD_WRITE` therefore
means a card write whose payload an authority supplied, and the inbox upload is the only such path. `ERASE` leaves the
enum: no implementation, no caller, no register row. `RADIO_TX` and `IR_TX` stay and are refused for every authority,
because the register names them. **Cost to reverse:** a line or two in a table the compiler static-asserts against
`HB_EFFECT__COUNT`; removing `ERASE` is undone by adding its two rows back, and a future erase cannot compile without
them.
**Corrected at `test_gate.c` while writing rule 2 (`149d7e5` and the commit after it).** The claim that `IR_TX` and
`ERASE` are "refused" is wrong, and the check found it by running red: with everything granted and a covering token the
gate **allows** both. `IR_TX`'s claim `C15` is `HB_DEC_STUB`, not refused, and `ERASE` has no claim row, so the class
path has nothing to refuse. What stops an infrared transmit or an erase today is that nothing implements either, not the
gate. `RADIO_TX` (`C13` refused) and the four action classes are refused for every authority, and that is now asserted at
runtime for all four authorities including `HB_AUTH_PASSIVE`. The register is right about the other two: a stub is
something the product intends to do and has not built, so a test forbidding `IR_TX` from ever being allowed would forbid
the feature it protects. What the row asks of them is that the call site consults the gate, names the effect, and is
refused with no authority - which the loop over every effect asserts.
At `7aa811e` the gate decides four effects: `SCOPED_APP`, `GPIO_DRIVE`, `CONSOLE_WRITE`, `LOCK_SET`. `RADIO_TX`
has no call site (a comment at `hb_hal_wifi.c:143` says it is "not a default"), `CARD_WRITE` is recorded with
`HB_OK` on the web path rather than gated (`hb_web.c:323,342`, with the proof string "ungated: management token"),
`ERASE` has none, and `IR_TX` is gated at `hb_hal_ir.c:15` behind a function nothing calls (Q154). Four of the
twelve are decided; four more are refused by design and correctly; and the four that matter most for what this
device can do to a radio, a card or a lock - radio transmit, card write, IR transmit, erase - are a comment, a
record, a gate nothing calls, and nothing.
**One effect in this enum is outside the register on purpose, and it says so where it is declared.**
`HB_EFFECT_BASELINE_SET` (marking a network known, or forgetting one) has no claim row and no capability bit. It is
not an oversight: it cannot cause an effect on the world, it can only narrow what the device alerts on, and an
operator who marks a rogue AP as known has silenced a detection - which is why the change goes in the chain with
the authority that made it. A claim row would put a capability in the register that grants nothing, and a
capability bit would be a lock on nothing. What keeps it honest is the record, not a gate. Under Q353 closed's per-effect
authority table it must still declare what it accepts: `scope_token`, because changing what the device alerts on is
an engagement decision, and a silent default is the thing that table exists to prevent.
*Why here:* a token is only worth minting for an effect the gate actually stops. Late cost: the station and the
token work land on a gate that decides half of what its own header claims.
**11a. The CBMC fill proof does not prove anything yet.** `tree` **Done at `d70576b`, and `c004bf8` for the token bound.** **State:** closed @ d70576b.
`fill_proof` is the proof that a refused token writes nothing to the scope. It has not compiled for some time -
its stubs had drifted from the headers (`hb_crypto_verify_msg`, `hb_event_publish_simple`) - so it has been
counted as a passing proof while it was not a proof at all. With the stubs brought back into line
(`ef35b47`) it compiles and fails on three real questions, named here so none of them can be waved through:
1. **An unwinding assertion in `hb_claim_by_id`.** The proof passes `--unwind 4`; the claim table is 30 rows.
   Close it the way `host/tests/cbmc/run.sh` now closes the same hole in `gate_proof`: derive the bound from
   the table so it cannot go stale.
2. **An arithmetic overflow on `t.not_after - now` in `hb_scope_install_token`.** My read, for the auditor
   rather than for me to decide: the signed subtraction itself looks unreachable, because `hb_token_verify`
   refuses a wall-window token unless the clock is SNTP and `now >= 0`, and the proof cannot see that because
   the install path calls `hb_time_unix()` a second time. The line under it is reachable with a legitimately
   signed token: `(uint64_t)(not_after - now) * 1000` wraps uint64 when `not_after` is near INT64_MAX, and
   `expires_ms` wraps again, so the scope either dies at once or never expires. `not_after` is a raw int64
   with no upper bound. Close it with a documented maximum token lifetime, refused at verify or clamped at
   install, written in `hb_token.h` so the arithmetic cannot wrap - and ask the auditor whether the operator
   tooling can produce such a token today.
3. **A `vsnprintf` unwinding assertion.** The proof walks a formatting path with no bound on the length it may
   write. Close it by bounding the input or asserting the maximum, not by raising the unwind until it stops.
*Why here:* it is the same class as items 1, 9 and 11 - a gate whose green line was believed and whose content
was not - and it is cheap now, while the proof is still small enough to read. Late cost: the one proof that
stands between a refused token and a scope write stays unproven, and a token's lifetime stays unbounded in a
place nobody is looking.

**What closed it.** The unwinding assertion in `hb_claim_by_id` went with the bound derived from the claim table
(`run.sh`), and `fill_proof`'s `--unwind 4` became 96, measured: 64 fails the assertion, 96 verifies. The overflow on
`t.not_after - now` went with `HB_TOKEN_MAX_WINDOW_S` at `c004bf8` - bounded at verify, clamped where the span is used,
with a ceiling in the minter. The `vsnprintf` assertion went with the same measured bound and `--unwinding-assertions`
left on.
**And the part nobody had noticed:** F1a, the assertion that a refused token leaves the scope untouched, was
unreachable. CBMC zero-initializes objects with static storage, so the stub's `g_verify` was the constant `HB_TOKEN_OK`
and the block's `assume(g_verify != HB_TOKEN_OK)` had no satisfying path: every assertion in the refusal branch was
vacuously true. Three plants stayed green - deleting the refusal, writing `s_scope.token_installed` inside the refusal
branch, and writing it at function entry - which is how this proof came to report a colour it had not earned twice
over. `--nondet-static` makes the block reachable, and `host/tests/cbmc/plants/fill_plants.sh` requires all three
plants to fail it, in the tree, so a dropped flag is a red gate rather than a quiet green. The same drift was in
`gates.yml`, which carried its own copy of every proof with flags that could not pass; it calls `run.sh` now.

*Item 11a is numbered by letter so that the rest of the queue keeps its numbers; it belongs in this band,
after item 11, because it is a gate that reports a colour it has not earned.*

**11b. The card write on the web path is recorded, not gated (Q353 closed).** `tree` **Done at `7e5cbf0`, Q357 included.** **State:** closed @ 7e5cbf0.
**Landed so far:** the authority input (`hb_authority_t`, values none, scope_token, management_token), the
per-effect table `HB_EFFECT_AUTH_LIST` beside `hb_gate_effect_perm()` with `HB_EFFECT_AUTH_ROWS` asserted against
`HB_EFFECT__COUNT` so an effect without a row does not compile, the new decision
`HB_GATE_REFUSED_AUTHORITY`, and every existing call site passing `HB_AUTH_SCOPE_TOKEN` - which makes visible in
the code the invariant that every effect today requires a scope. `HB_EFFECT_BASELINE_SET` declares scope_token.
**Landed since:** the authority input and its refusal (`785e08f`, `1e60332`, with four refused-class assertions,
a CBMC proof over every effect and three plants that turn it red), `hb_web.c` gating the card write under the
management token with the record naming the authority (`6216d1a`), and Q357 (`5c220e4`, `3ffb075`, `1dc3f19`,
`7e5cbf0`) - the baseline's forget, its list, the gated writer in hb_baseline.c, the console commands, and the
FORMATS.md table over all thirteen effects saying what can change after each record. Q357's findability answer is
a filter: effect baseline_set and decision allow, adds minus forgets, scoped by the boot id the authorisation
record already carried.
`hb_web.c:324-342` records the inbox card write with `hb_effect_record(HB_EFFECT_CARD_WRITE, ...)` and never calls
`hb_gate_check`; the proof string says "ungated: management token". One effect class, two authorities. The inbox is
the directory `app_mission.c:100-105` reads a token from, so a client holding the management token with transfer on
can place the file the operator then presses install on as a signed scope.
The decision is his and it is the gate, not a narrower sentence: call `hb_gate_check` on that path with the management
token as the authority, and have the record name that authority. A narrowed claim would leave a card write the gate
never approved, and the chain could then no longer tell "the gate approved this" from "the HTTP path decided for
itself".
**The finding this item has to settle first:** whether the management token can be expressed as an authority in the
current gate interface at all. It cannot: `hb_gate_inputs_t` carries `boot`, `scope_active`, `scope_confirmed`,
`token_covers` and `perms`, and `hb_gate_check_target` takes only an effect and a target, so no authority other than a
verified scope token has a way in.
**Where the per-effect rule cannot live.** He asked for the authority rule in the claims table. It cannot go there
without a second code path: the claims table is keyed by claim id, `hb_gate_effect_claim()` returns NULL for
`HB_EFFECT_CARD_WRITE` (no row governs it, by design - "a row that does not exist is not a refusal"), so a column
there would say nothing about the one effect this item is about unless a CARD_WRITE row is invented, which changes
what the register means. The home that keeps one code path is the per-effect table beside `hb_gate_effect_perm()`,
which is already keyed by effect and already answers "what does this effect need" in one function. Reported before
writing, as asked.
*Why here:* it is an effect the gate only pretends to decide (item 11) on the one path where a file arriving over the
network becomes something an operator installs, and it is error class, not a feature.
**11c. The arm step, and the install that proves a trusted key end to end.** `tree` **Done at `c29fd445`, both halves.** **State:** closed @ c29fd445.
`hb_app_arm()` exists, `hb_app_launch()` does not require it, and nothing calls it: the confirmation step the product
promises in its own words is prose. The fix is a caller, not a deletion - an ARM control on Recon, launch requiring
armed for a gated app, and disarm on launch, on END and on the scope ending.
The second half is the end-to-end install. The trust store now reaches `hb_crypto_keys()` (test_trust walks
`hb_trust_offer()` to `hb_crypto_keys()`), but nothing in the tree takes a real signature through
`hb_crypto_verify_msg()` to `hb_scope_install_token_file()` with a key that came from the store. That path exists and
is compiled by the device build and by `render-crypto`, and no test walks it, which is the shape this queue exists to
name. It needs mbedtls in the suite, so it is the one item here whose test decides how the suite is built.
*Why here:* it is the row C03, it is tree work, and the first-use screen is now a path that ends at a key no verifier
has been shown to use on a real token.

**11d. A task that ended, and no way to tell that from a task that crashed.** `tree` **Done at `801095f`.** **State:** closed @ 801095f.
`hb_app_note_crash()` and the restart-once rule existed with no caller, and nothing in the tree could separate a body
that returned from one that was asked to stop: both left `running` false and neither said why. `hb_task` gains an
exit callback called after the body returns and before the task clears running; Wi-Fi and BLE register one that reads
the cancel flag and counts a crash only when nobody asked for the stop. `hb_app_crashes_for()` gives the count a
reader and the Wi-Fi page shows `FAILED xN` in danger colour, which is a sentence the operator reads, so it ships
with a frame rendered from `801095f`. `test_app_crash` holds the three cases on the host pump: a return counts a
crash and restarts once, a second leaves the app `FAILED` without restarting, a cancelled body counts nothing.
Removing the exit call from `task_entry` failed seven of its thirteen checks, measured before the fix went back in.
The harness cannot show when a real scheduler runs the body or that a real blocking receive waits; the suite header
says so. A body that never returns cannot be timed out on the host either: the pump's bound is on dispatches, and a
real timeout needs a separate process, which is the idea recorded on this row and not built under the freeze.
*Why here:* it was the last thing the crash counter needed to be a path an operator can walk rather than a value built
and never read.

**11e. The config layer that erased the partition and called it a boot.** `tree` **Done at `ae868ba`.** **State:** closed @ ae868ba.
`hb_config_init()` sent `ESP_ERR_NVS_NO_FREE_PAGES` and `ESP_ERR_NVS_NEW_VERSION_FOUND` to one `nvs_flash_erase()` and
then returned `HB_OK`, so a device that threw away its PIN, its grants, its case id, its AP secrets and its per-case
high-water rollback counts looked exactly like a device that booted. The rollback counts are the anti-replay floor, so
that wipe re-opened a window the product says it closed. init now erases nothing and returns `HB_ERR_FULL` or
`HB_ERR_VERSION`, which are two codes because the two conditions are not the same repair and only one is data loss;
`hb_config_erase()` stays the one path that erases and keeps no caller on a boot path. The suite needed a fake the
tree did not have - the two ESP-IDF headers, `host/port/include/nvs.h` and `host/port/include/nvs_flash.h`, and a
stub behind them that records the calls it receives -
and `test_config_wipe` asserts call counts, not only return values, because the pre-fix code erased and came back
`HB_OK`: a result-only suite would have passed on the defect. Pre-fix body swapped in: six checks red on both
conditions, measured before the fix went back. No frame: the row changes what a boot path returns and adds no
sentence the operator reads; that sentence is Q384 closed's.
*Why here:* the row was read as a config defect and is a data-loss defect on the device's own anti-replay floor.

**11f. A forgery count that is incremented and never shown.** `tree` **Done at `7bdd85d`.** **State:** closed @ 7bdd85d.
`hb_radio.c:352` increments `s_cap_forgeries` when the capture path drops a frame that fails its check, and
`hb_hal_capture_forgeries()` at :275 is the only reader - and nothing calls it. So the tree counts forgeries and tells
nobody. The answer is a caller: a forgeries count belongs on the evidence or radio screen, in the same voice as the
rest of the counters. Deleting it would delete the only measurement of an attack the product claims to notice.
Closed at `7bdd85d`: the settings screen carries a Capture check row that says what the number counts - "no frame
refused as forged", or "N refused as forged" in warning colour. `HB_SETTINGS_FORGED` is the harness hook, because the
harness cannot run a capture. The row sits below the fold at scroll 0, and it is framed: `HB_SCROLL_PX=800` puts it at y 118 to 133
with `v:1` and no `miss`, and the frame from `71091fa` shows `Capture check / 3 refused as forged` whole
in warning colour. The hook that does it is Q397's, and the first version of that hook scrolled a label
and reported an unmoved picture - the plan doc keeps that wrong reading next to the tree dump that
corrected it.

**11g. The event bus has a subscribe nobody calls.** `tree` **State:** open.
`hb_event_subscribe()` (`hb_event.c:36`) and `hb_event_unsubscribe()` (:48) are the only way anything could listen to
`hb_event_publish()`, and nothing in the tree calls either. That makes the listener list permanently empty, which
makes `hb_event_publish()` a log call with extra steps - a defect of the whole bus, not of two functions. Answer is
one of two: a subscriber that earns the bus (the activity panel is the obvious one), or the bus is deleted and its
publishers go back to `hb_log`. This one needs a decision with the screens in front of it, not a mechanical caller.

**11h. Same surface, unsubscribe.** `tree` **State:** closed @ ab253e4.
**Closed at `ab253e4`, decided as the limit rather than a caller.** Nothing in the tree is torn down: the only subscriber is the UI event callback in `hb_ui.c`, which subscribes once for the process lifetime. `hb_event.h` now says so, and says the baseline entry is deleted in the same change that lands a surface which goes away. The entry stays in `callers-baseline.txt` with that decision in its reason column, so the gate keeps naming it on purpose. Folded with 11g; kept separate so the row count matches
the gate's list and so nobody closes 11g by wiring a subscribe with no unsubscribe.

**11i. The publish path with no caller outside its own file.** `tree` **Done at `7bdd85d`.** **State:** closed @ 7bdd85d.
`hb_event_publish()` (`hb_event.c:54`) is called from `hb_event_publish_simple()` in the same file, and the gate
counts only callers outside the file. Either the wrapper is the whole public surface and `hb_event_publish()` becomes
static, or a caller outside the file wants the full event. Read the callers of `_simple` before deciding.
Closed at `7bdd85d`: it is `publish_full()` and static, and its header declaration is gone - the wrapper is the
surface.

**11j. The trust decision is only called from its own file.** `tree` **Done at this commit.** **State:** closed @ f968cc8.
`hb_trust_decide()` (`hb_trust.c:10`) is called at :147 inside the same file. It is the function that decides
UNPROVEN/TRUSTED, and nothing outside the file can ask it. Either the verify path should ask (a real caller, and the
first-use screen already says "Trusted from now on" - the reader exists in prose), or it is static.
Closed: it is `trust_decide()` and static, and the truth table is driven through `hb_trust_init()` and
`hb_trust_state()` with the store's strings fed through the config layer and the chain written on the harness card.
The one row the public path cannot produce - a null fact set - is gone from the suite and is reported to main rather
than kept by leaving the function public.

**11k. The state name, same shape.** `tree` **Done at `1dad152`.** **State:** closed @ 1dad152. `hb_trust_state_name()` (`hb_trust.c:23`) is called by a
log line in the same file. The screens print their own words, so this may be static; if a surface should print the
store's own name for the state, that is the caller.

**11l. The refusal sentence, same shape.** `tree` **Done at `1dad152`.** **State:** closed @ 1dad152. `hb_trust_refusal()` (`hb_trust.c:35`) is called by
`refuse()` in the same file. Same answer as 11k, and the two should be decided together.

**11m. Nothing can read the trusted key's PEM.** `tree` **Done at `5ac4a51`.** **State:** closed @ 5ac4a51.
`hb_trust_pem()` (`hb_trust.c:164`) has no caller, so the verifier never takes the key from the store - which is the
C03 path in item 11c, seen from the store's side. Answer is a caller, and it is the same work as 11c's end-to-end
install; if 11c lands, this closes with it.
Closed at `5ac4a51`: the accessor is gone. The key does reach the verifiers - `hb_trust_init()` installs
`trust_key_source()` as the seam `hb_crypto_keys()` reads, and test_trust walks that wire to the key id and the PEM -
so `hb_trust_pem()` was a second door onto the same key that no caller used. Removed rather than given a caller.

**11n. Nothing can read the key id.** `tree` **State:** closed @ b52d8f4. `hb_trust_key_id()` has two callers: `app_mission.c:223` prints it on the mission page beside the fingerprint, and `test_trust.c:119` asserts a restart keeps it. `check_callers` does not list it among the 15 uncalled definitions at HEAD, so the gate sees the call too. The row's line number had moved; the accessor is `hb_trust.c:189`.
The record cites a key id; if the evidence writer does not take it from the store it is writing a constant. Read
`hb_evidence.c` before deciding - the answer may be a caller in the record, which would make the citation true.

**11o. The fingerprint's reader may be a file the gate does not scan.** `tree` **State:** closed @ b52d8f4. `hb_trust_fingerprint()` is called at `app_mission.c:223`, in the same note as the key id, and `check_callers` does not list it as uncalled - so the reference is a caller the gate counts, and the blind spot this row suspected is not there.
`hb_trust_fingerprint()` (`hb_trust.c:166`) is referenced from `app_mission.c`, and the gate still lists it, so the
reference is not a caller the gate counts. Either the call is inside a path the host build does not compile (then it
is a caller and `check_callers` should learn to see it), or it is dead. Read `app_mission.c` first; this is the one of
the fifteen most likely to be the check's blind spot rather than the tree's.

**11p. Nothing can replace a trusted key.** `tree` **State:** closed @ 8d0cf61. **Closed at `8d0cf61`, on his reading (D131, cost to reverse in the decision).** `trust replace <key id> <reason>` on the console; and `chain_scan` matched a record name the writer never produces (found by linking the real chain). The study, plan and review behind it were working notes and are not in the
repository (`6a37803f`). `hb_trust_replace()` (`hb_trust.c:244`) has no
caller, so a key can be trusted once and never rotated. That is either a deliberate limit to be written down in the
trust module's header, or missing wiring on the trust screen. The answer decides whether the product can rotate a key
at all.

**11q. The boot fault is recorded and never read.** `tree` **State:** closed @ 3f66db8.
**Closed at `3f66db8`.** Both fault paths in `qareen.c` now log `hb_result_name(hb_boot_fault_result())` beside the note they already logged, so the code the boot fault concluded reaches the log instead of being written and dropped. The boot screen keeps drawing the headline it drew; nothing on the glass changed. Red first: the baseline line removed made the gate report "1 new of 574 definitions". `hb_boot_fault_result()`
(`hb_bootfault.c:28`) has no caller, so whatever the boot fault path concluded is written and dropped. Q393's boot
sentence reads something else. Answer is a caller on the surface that already exists, and it is the same defect class
as Q391 closed.

**11r. The baseline can be written by nobody.** `tree` **State:** closed @ ab253e4.
**Closed at `ab253e4`, decided as the constant the row offered.** Nothing calls `hb_baseline_set()`, so the baseline is a constant for the life of the boot, which its RAM-only design already said. The other branch - the scan path records what it saw - needs a surface that shows a scan result and an operator action on it, and neither exists in the tree. `hb_baseline.h` now carries that, and the baseline entry carries the decision in its reason column. `hb_baseline_set()` (`hb_baseline.c:40`) has
no caller, so the baseline the detection path compares against is never updated by anything in the tree. This is the
largest of the fifteen: either the scan path records what it saw (a caller), or the baseline is a constant and the
module's header has to say so.

**11s. A case can be created only by its own file.** `tree` **State:** closed @ 58e1061. **Closed as stale, found closed.** Item 33 (`58e1061`) gave `hb_evidence_case_new()` its caller: `case begin [name]` in `hb_console.c` (`body_case_begin`), and `test_case_begin` drives it. The `callers` gate agrees: it is on no baseline. Original text: `hb_evidence_case_new()`
(`hb_evidence.c:331`) is called at :358 by the unassigned-case fallback in the same file, so the tree can create a
case only when it has none. Answer is a caller on the flow that starts a case, or static with the fallback named as
the only creator.

**11t. The unit id, same shape.** `tree` **Done at `7bdd85d`.** **State:** closed @ 7bdd85d. `hb_evidence_unit_id()` (`hb_evidence.c:348`) is called
only inside `hb_evidence.c`, three times, all in the record writers. That is a real use inside one file, so the
answer is most likely static - and the header's promise that a record carries a unit id stays true.
Closed at `7bdd85d`: it is `unit_id()` and static.

**11u. The scroll that was measured and never happened.** `tree` **Done at `f6295e6`.** **State:** closed @ f6295e6.
`hb_app_body_fit()` shrank the body to the rows that fit, so a record with more rows than the region holds left the rest
unreachable - not clipped, not hidden, not scrolled, simply not there - while `s_scroll_px` measured exactly how much
was missing and the frame record printed that number as `scroll`. Two frames in the tree lose content this way today:
mission center 251 px and csi motion 102 px. Now: the record reports the offset drawn (`hb_app_scroll_px()`) and the
measurement under its own name (`hb_app_hidden_px()`); the body keeps the region's height and scrolls when there is
more, and still ends on a whole row when there is not; the harness can put a frame at an offset (`HB_SCROLL_PX`),
refuses a frame whose region did not move, and carries the sentence that an offset is not a drag in its header, in
every layout record and in `check_frames`, which refuses a record with an offset and no sentence. Mission center at
offset 251 differs from offset 0 by 1963 pixels and draws the paragraph that was unreachable; both frames from
`4cf0fdc`. The first reading of this row was wrong and the plan doc keeps it: the harness scrolled a label, reported
an unmoved picture, and it took the object tree to show the row was inside the page region all along.
Closed with six frames from `f6295e6`, all inspected: mission center and csi motion at offset 0 and scrolled on the
320x240 board, and mission center at 0 and scrolled on the 170x320 board. The offsets settle on a line - 242, 96 and
346 instead of 251, 102 and 348 - because a drag stops partway through a line and a paragraph's lines are its
boundaries; `hb_app_body_snap()` runs on `LV_EVENT_SCROLL_END` and the harness calls the same function, so a frame
shows what a person sees after the drag settles rather than an offset no finger leaves the page at.
*Why here:* it blocked the honest verification of other rows - 11f's sentence could not be framed while it stood.

**11v. The narrow board's header spends more height than the content it labels.** `tree` **State:** closed @ 2189170.
**Closed at `2189170`, his reading recorded as D134.** The header reserved two rows for the axes line on a narrow panel and drew one line in them, because the row count came from page_budget asking how many rows the full words needed while axes_draw asked whether they fitted on ONE line and folded when they did not. The second row drew nothing: that was the empty band under the pill, and the line was abbreviated on top of it. One decision now - the rows decide the words. Measured on the frames: t-embed and t-display-s3 (170x320) header 90 unchanged, axes two rows reading OBSERVED NONE / CONFIRM NONE where one of two rows read OBS NONE / CF NONE; t-deck (320x240) header 53 and one axes row, unchanged; cardputer (240x135) has no header band, unchanged. The height itself did not shrink: 90 is three facts at 170 px (title 30, pill 22, two axes rows 34, two 2 px gaps), and giving the record more would mean dropping one of them. What the record was losing was a row that drew nothing. Original text:
On the 170x320 board the Mission Center header truncates to `OBS NONE / CF NONE`, the UNPROVEN pill drops onto its own
line, and the band between the header and `ASSESSMENT SCOPE` is empty - the header is taking height the record needs.
Found by looking at the narrow scroll frame from `f6295e6`; it is the header, not the scroll. Fix in the header's own
metrics, not by shortening the axes line: that line says what has been observed and confirmed, and its truncation is
the second half of the same defect.
*Why here:* on that board the page shows less of the record than the panel can hold, which is the loss this queue keeps
finding.

### Band 2: needs his decision, then the work lands
**Closed at `79c75ec`.** `host/render/check_effects.py` carries four rules and `host/tests/test_gate.c` carries the
runtime one: every effect is decided or declared refused (14 effects, 7 and 7); the refused ones deny every authority
(`RADIO_TX` and the four action classes, asserted for all four authorities including `HB_AUTH_PASSIVE`); every
world-writing HAL call sits in a body gated for its own effect (1 call site, `hb_hal_gpio_write` in `body_drive`, with a
table the checker owns and an unclassified function failing); and the one file that receives on a socket asks the gate
before it opens a file for writing (`hb_web.c`, gate 231, write 289). Each rule has its self-test and was shown red on
the code as it was. Gates 42 of 42, suites 62 of 62, `push.sh` 39 of 39 with the device build clean. The review that went
with it - what the row found, what the instruments got wrong on the way, and what the rules do not prove - was a
working note and is not in the repository (`6a37803f`).
**12. One plan, one numbering.** `tree` **State:** closed @ 92279d3.
The planning documents disagree with the tree and with each other: `docs/PHASES.md` still says the input drivers are
"not written" and they are; one of the planning documents numbered phases 0 to 5 while the four-phase queue numbers
four and has phase 1 closed; `docs/GATES.md` quotes 17 test suites where the tree now runs 20, and
`docs/UI/REFERENCE-CHECKS.md` still says the sweep is green at 128 frames where it now renders 250. He said this
morning that the phases had not moved; part of that is that the documents still read as yesterday.
*Why here:* it is a half-day, and it is the map every other item is read against. Late cost: he keeps reading a
status page that is wrong in our favour.
**Closed at `92279d3`.** `host/tests/gen_docs_counts.py` (gate `doc-counts`, fast set, selftest 5 of 5) derives the suite count `docs/GATES.md` quotes and fails on drift, shown red on a changed number and green on the restored file. The frame count left `docs/UI/REFERENCE-CHECKS.md` because it is a property of a run. `docs/PHASES.md` says the input drivers exist and were never run on a board. The three numbering documents each say which question they answer. What it does not cover was written in a review that was a working note and is not in the repository (`6a37803f`).
**12a. Ten receive-only detectors, each with a signal it can fail on.** `tree` **State:** open.
From him: jam detection, channel analysis, dual-band analysis, Wi-Fi spectrum, NRF24 spectrum, sub-GHz spectrum,
sub-GHz waterfall, sub-GHz listen, AP info, and passive BLE scanning.
**The licence constraint decides how they get in.** Bruce is AGPL-3.0, and copying any of it makes Qareen AGPL -
his decision, and one he has not made. So: written in this tree from the protocol behaviour. No vendored Bruce
files, no copied functions, no pasted tables of constants. Read the behaviour, write the code. Writing from
behaviour sidesteps the question entirely and puts no licence obligation on him before he has chosen one.
**The requirement that matters more than the code: every one of the ten must come with a signal it can fail on.**
A defence device that says "jammer detected" and is not detecting anything is worse than one that does not claim
to, because it hands the operator false confidence. For each capability the plan says what a real signal looks
like, what a false positive looks like, and what the operator sees when the detector is not sure. A capability
that cannot be made falsifiable with the hardware on the bench is left out and the reason written down, not
shipped as a claim.
*Why here:* after Q353 closed, because Q353 closed defines the per-effect authority table and the static assertion, and every
one of these is an effect that will have to declare an authority - adding them first means reworking them. After
the register mapping, because that is the order he gave. Receive-only, so none of them needs a transmit authority;
several still need a scope to be on, and the plan says which.
**12b. The device source list is written by hand, so a new file is in no image until someone notices.** `tree` **State:** closed @ fb615b7.
**Closed at `fb615b7`.** `host/render/check_srcset.py` (behind `make srclist`, which runs first in `make tests`) now walks `src`, `interfaces` and `boards` and requires every `.c` to be named in the CMakeLists `SRCS` block or included by name from a source that is, so a file in neither image fails on the run that adds it. Shown red on a planted `src/core/hb_orphan_probe.c`, naming the file and the two ways out, and green on the tree: 90 `.c` files, 1 compiled inside another (`hb_manifest_gen.c` inside `hb_board_profile.c`), 89 in the device build. There is no exclusion file: nothing needs one today. The study, plan and review were working notes and are not in the repository (`6a37803f`).
`components/qareen/CMakeLists.txt` lists its sources one path at a time, and so does `SRC_HB` in
`host/render/Makefile`. Q357's writer, `hb_baseline.c`, was added to neither: twenty-seven host suites were green,
one of them the suite that tests that very file, and the target build was green, because the file was in neither
image. `find build -name '*hb_baseline*'` returned nothing. Only `srclist` and a look for the object file caught
it, and `srclist` caught it after the suites had already said the tree was fine.
The question is not "should the list glob" - it should not; a glob in a build is its own trap, where a file's
presence depends on when CMake last ran. The question is what makes a file's absence from every image impossible
to miss at the moment it is added. `srclist` running first in `make tests`, ahead of the suites, is most of the
answer and is now the case. Whether it is the whole of it is the open part: the check compares two hand-written
lists against each other, so a file added to both and to neither image would still pass, and the only thing that
would catch that is the build itself. Plausible completions are a check that every `.c` under `src/` appears in
CMakeLists.txt or in a reasoned exclusion, and a post-build assertion that the image's object list matches it.
**13. Whether the first unit burns the fuses.** `him` **State:** closed @ a53c04c.
**Closed at `a53c04c`: he chose A, the first unit burns nothing.** Recorded as D130 with his reasons: no board exists, so nothing in the tree is evidence for the encrypted options; eFuse bits are one-way; release mode needs the signer (item 14), an over-the-air update path and a recorded key ceremony. D35 and D42 now say they are the release target and name those preconditions, and `docs/RECOVERY.md` says "as it ships" rather than "never", so the two documents no longer contradict each other. Moving a physical unit to B or C is his decision at that time, on that unit. The study was a working note and is not in the repository (`6a37803f`).
It found the tree contradicts itself (RECOVERY.md says never; D35, D36, D42 assume yes; the build says no) and the choice is A (burn nothing), B (development-mode encryption and a spare digest) or C (release mode). It waits on his answer and nothing in the tree is changed.
`CONFIG_SECURE_BOOT`, flash encryption, NVS encryption and app anti-rollback are all unset at `d630462`, so only the
SoC capability is on, while the provisioning design assumes the rest; `docs/RECOVERY.md` says outright that secure
boot and flash encryption are never enabled by this firmware. That is a decision standing between the design and the
first physical unit, not a defect.
*Why here:* it is the highest-stakes row in this band because it is irreversible on a unit - eFuse bits cannot be
cleared, and a device that has been through the ceremony can never take a plaintext UART flash again. Nothing above
band 5 depends on it; the first board does.
**14. The provisioning station.** `him` then `tree` **State:** open - there is no station: `tools/station/` is a
README and one commit that reserved the directory, and no branch carries a station file. What the tree does have is
the operator's token minter at `host/tools/hb-token-mint.c` and an end-to-end suite that installs a token it signed,
so the device's verifier is proved and nothing signs but a development key. Whether a station exists is his answer.
`tools/station/` is a README and nothing else. No end-to-end signed token has been produced anywhere in this
repository, and the host token vectors use a 32-bit hash as a stand-in for the signature. The device verifies
(`hb_token_verify` from `hb_scope.c:71`); nothing can sign.
*Why here:* it is the only thing that turns the authorisation story from a verifier with nothing to verify into a
product claim. The minimum that makes it real: mint and sign a token for a named operator, scope, case, effect set
and window; verify an evidence chain against the key it claims; print a provisioning record with serial and key
fingerprint. Nothing else in it is needed to close the gap.
**15. A signature on the evidence head.** `him` then `tree` **State:** open.
The chain is a hash chain with no signature on the head, so anyone with write access to the card can recompute it
end to end. What it would take: sign the head with a key the device does not hold, and check that signature when
the card is read. That is the station's second job and it cannot land before item 14.
*Why here:* it is the largest single hole in what the device claims to prove, and it is the one a buyer will ask
about first.
**16. Card writes from the network: a token or not.** `him` then `tree` **State:** open.
`/put` is reachable from the network behind the management token the device shows on its own screen, and the
card-write effect is recorded rather than gated: the code writes the proof "ungated: management token" and its own
comment says whether a signed scope should also be required is an open decision with the user. The answer decides
whether `CARD_WRITE` is wired as a gate (item 11) or left as a record.
**16a. The management token is a permanent secret that travels in a URL.** `tree` **State:** open.
Q353 closed made the card write depend on the management token, which makes the token's secrecy load-bearing. Three
questions asked of the tree at de4a94e, answered from the code rather than from the design:

*Does the device log it?* Not in our code: `deny()` logs a fixed reason and the count of refusals, and the web
log lines name a file and a byte count, never the query string. The framework does, at DEBUG: `httpd_parse.c:87`
logs `received URI = %s` with `r->uri`, which holds the query, so a build with debug logging writes the token to
`system.log` on every request. At the shipped INFO level that line does not emit. The one WARN-level line that
names a URI, `httpd_uri.c:237` "handler not found", prints the path only - `httpd_uri.c:314` passes the UF_PATH
field and its length - so a mistyped path does not leak the token.

*Does the page load anything off-device?* No. `index_get` serves inline CSS, no script, no font, and its only
two links are `/status` and `/files` on the same origin with the token echoed in. A third-party Referer is not
reachable from this page. The exposure is the operator's own URL: browser history, the address bar, and any
access log or proxy in front of the device.

*What does the operator do when it has leaked?* Nothing, because there is nothing to do. `ap_token` is minted
once - sixteen hex characters from `esp_random`, stored in config - read at boot, never regenerated and never
expiring (`hb_netmgr.c:33,63`). No rotate command exists in the console, the Settings screen or the web surface.
The only way to change it is a config erase, which is RECOVERY.md's targeted route or a full erase. That is the
gap this item exists for: a permanent credential with no rotation and no revocation.

Nothing here is fixed yet, and the order stands: behind 11b (Q357). The plausible fixes are a rotate command
that mints and stores a new token and writes an effect record for it, a lifetime on the token, and taking it out
of the query string into a header or a cookie - each of which changes a surface an operator uses, so they are
his to choose between, not mine to pick.
**17. What the Evidence button records.** `him` then `tree` **State:** open.
Today the button writes one fixed sentence ("operator note: passive survey, no active testing performed") to one
fixed filename, `note-0001.txt`, so a second press answers "already in the case" and the operator's own words never
enter the record. The decision is what the artifact should be - a typed note, a named observation, a template with
fields - and it decides the artifact's kind, its fields and what reads it back (item 4). C01, "RECORD WRITTEN", is
the claim it serves.
**18. Where the manifest lives (Q96).** `him` then `tree` **State:** open.
The boot trust check verifies `manifest.bin` against `manifest.sig`, but the manifest lives on the storage partition,
and a mount failure makes the boot UNCHECKED and allowed. The code comment names three candidates - a dedicated
internal partition, NVS, or the manifest region inside the app image - and records his leaning (keep it allowed for
now, because failing closed would break every development board) as a leaning, not a decision. This belongs with
the station decision because it decides where the key and the manifest live.
**19. State before prose on every app page.** `tree` **State:** open.
Defense Center spends all 89 px of its content area on a paragraph that needs 135, so its state word and every
counter sit behind it. One change in `hb_app_panel`, inherited by every app: the state word first, prose after it.
**20. A badge only where the tile's state differs from the screen's.** `tree` **State:** open.
A badge that repeats what the page already says costs the label its room. Drawing it only where the tile differs
gives each label back about 74 px.
**21. One footer shape on every panel.** `tree` **State:** open.
Position, plus the one action on the focused object. The footer's shape differs by page and by board today.
**22. The launcher at 240x135 is a list, not a grid.** `tree` **State:** open.
At 240x135 the launcher shows 2 of 20 tiles and says "18 MORE" where a list would show 4, and the 170x320 panel
already renders a list, so 135 is the only panel still using a grid it cannot afford. This is one concrete answer
to item 8's question about what the smallest panel gives up.
**23. The reference's remaining patterns, in its own order.** `tree` **State:** open.
1, 2, 7 and 8 first (output promoted to a full screen; frame-based pagination at 135; loading as a named state with
elapsed time and cancel on every scan; empty state as a sentence on Wi-Fi, BLE, Files and Sensors), then 3, 4 and 5
(repeat and acceleration on a long list; marquee only on the selected row; disabled entries skipped), which need the
list model to expose selection and refusal to a host test - item 7 - and then 10 and 9 (the boot gate with a
countdown; the one-screen first run). Pattern 6 is item 10.

One line of caution for whoever reads the frames: in the harness the intro does not advance, and frames 1 to 3 are
byte-identical, so no claim about the intro may rest on them.

### Band 4: features (existing first, then one new)
**24. The Sub-GHz receive path.** `tree`, then `card` to prove it **State:** open.
C12 is a STUB: `app_subghz.c` draws module status and nothing else, there is no receive parser, and
`hb_hal_subghz_present()` answers the board's own probe: hb_hal_board reads the chip's VERSION register and reports the module when it answers, so on a board with a working CC1101 it is true. What is missing is the receive path, not the module. This is the one capability in the matrix that is promised,
registered, and absent.
*Why here:* of everything missing it is the one that changes what the device is. It is also the first place a
"power" claim can be made honestly, because a received frame can be shown and counted.
**25. The card and the Terminal.** `tree`, then `card` **State:** open.
The phase-4 feature: keyboard input in the Terminal on keyboard boards - **built and gated at `e40d064`:
`typed_proof.sh:11` runs `HB_BOARD=t-deck HB_TYPE=hello` and requires the field to hold `hello` at three poll costs,
and `typed` is in the fast set; what is not proven is a real keyboard on glass, which is this item's `card` half** -
a card read on first insert with the erase behind a yes, the device recognising its own card, a sealed form, the
filtered tool library with every refusal recorded. The key-storage question is decided in `docs/DECISIONS.md`
(eFuse HMAC purpose 8, refused by name when unprovisioned; metadata plaintext while artefacts are sealed) and needs
code rather than a decision. Four questions have to close in `docs/DECISIONS.md` before any code: key storage on a part with no secure
element (the HMAC eFuse is the answer, with its failure modes written beside it), what happens when the card fills
mid-write, how the library is signed and updated, and whether the sealed form is our own container or a
filesystem-level scheme.
*Why here:* it is the one new feature that serves an old one, which is the shape his standing rule allows.
**26. The comparison block.** `him` (it is being researched now) **State:** partly - research delivered, block not implemented.
A place in the queue for the gap list the comparison produces: what other firmwares do that this one does not, in
intelligence and in power, ordered by what it buys the device. **The contents are pending.** Nothing here invents
them; when the research lands, its items sort into this band by the same three tests, and the evaluation he asked
for is written from the same evidence.

### Band 5: needs a card (no date, and nothing above waits on it)
**27. Q279's six measurements.** `card` **State:** open.
Per-line flush latency p50/p99/max over 10 000 lines at the 256 KB cap, with the part number and filesystem beside
the numbers; the worst single stall against the 20 ms lock timeout with `s_dropped` at 0 or counted; the first
write after an open, measured alone; a 1 000-line burst with what was dropped and what the page says; a full card
and a card that refuses the open, in the page's own words; and the frame rate across a burst. The open decision
this settles: whether the lock covers the flush at all. All six are written out in `docs/DECISIONS.md`.
**28. The eleven hardware rows.** `card` **State:** open.
Q24 battery ADC against a voltmeter at three states; Q34 a scan stopped mid-dwell then a BLE scan, twenty times;
Q35 leases past 255 and a mode change with one held; Q36 a drive on every flash pin, refused by name before the
write; Q37 an input that fails to init and then answers; Q63 a probe off the UI task, longest frame measured;
Q66 walk-versus-still detection rates; Q70 a discharge curve against a calibrated meter; Q72 500 characters typed
with the radio busy; Q73 the same press at three durations, idle and busy; Q74 encoder detents against felt clicks
at three speeds. Each line in `docs/HARDWARE-VERIFICATION.md` says what a pass looks like.
**29. First boot on each board.** `card` **State:** open.
The panel init, the PSRAM allocation, the two SPI2 configurations agreeing, and the input drivers on glass. This is
the check that decides whether any of the above is a product.

### Band 6: keep visible, not work now
**30. The residual and unverified rows.** `tree` **State:** open.
a closed finding: the path from a state hide to the glass is unproven and its plant did not reproduce, so it stays open and a
report that calls it closed is to be corrected - item 7 is what closes it. Q303 closed: Defense and Terminal need a fixture
that fills their lists before their count rows count. Q282 closed and Q299 closed are open because the auditor has not re-read them
yet, not because they are believed wrong: that is verification owed, and it is not counted as work above. Q307 is
closed at `d630462` and its row is kept in band 1. And the audit's unread faces will produce more; they land here
first and move up only when they change what the device claims.

---

## Why this order, in one page

**Item 1 was first because it was the failure mode under all the others**, and it is done at `5ae318e`: the file can
sit in a working copy and in no commit, and nothing in the build could tell you which. The row stays where it was, so
that the next reader can see the shape and the proof rather than a gap.

**Items 2 to 4 are one argument: the record before the features.** They are the record's spine, and they are the only
part of the trust gap that needs nothing from him and nothing from a card. A unit id and a unique case id make every
case file attributable; a record for every refusal makes the file complete; a reader for every field keeps it from
decaying. They are cheap, they are the base of everything the device claims, and they get more expensive with each
surface that lands without them.

**Items 5 and 6 are under a day each and they are what makes the record checkable afterwards.** The chain gets a call
site, so a chain that is wrong is refused where it is written or where a case is opened instead of waiting for
somebody to type the console command; and every log line carries the build hash and the boot id, so a log copied off
a device says which image produced it.

**Item 7 is next because it changes what a check can ask.** The tree's evidence base is frames: a screen is proven by
a rendered picture and a rule read off a layout report. That is enough for geometry and not enough for state, which
is why a closed finding has now survived two probes that could not tell the fixed tree from the broken one. Three of this
morning's closures move from frame to assertion with it; the rest stay where they are, because a frame is the right
evidence for what a page looks like and the wrong evidence for what a widget's visibility flag says.

**Item 8 is what is left of the layout shape, and it is the harder half.** He has now seen that shape five times in
two days: a value that does not fit, a check that asks the wrong question, a page that loses a row, a string cut to
nothing, and a checker that could not see a tile. Each was fixed one page at a time. Q307, the value column, was one
of them and it closed at `d630462`; the 135 px grammar is the one that is a design question rather than a constraint,
because at that size the page cannot hold what the 320 px page holds and the choice is what it gives up.

**Item 9 is item 1's argument one page over.** The checker that passed 66 of 66 while a 135 px paragraph sat in 89 px
was asking whether a row overflowed and the thing on screen was a tile. That is not a missing rule, it is a rule that
cannot fail, and it is the one item in band 1 that the GUI session and the audit both point at.

**Item 10 is the reference's own completion gate**, and it goes before the other nine patterns because it changes
the action bar and the body is sized from the bar.

**Item 11 is the one that decides whether the token work is real.** The gate's header claims twelve effects; at this
commit it decides four, and the four that matter most for "power" - radio transmit, card write, IR transmit, erase -
are a comment, a record, a gate nothing calls, and nothing.

**The decisions are in their own band, and they gate three things only.** The station (item 14) gates the signature
on the head (item 15) and the manifest's home (item 18). The card-write token (item 16) gates how `CARD_WRITE` is
wired. The Evidence button (item 17) decides one artifact's shape. None of the twelve items in band 1 waits on any of
them, which is why the queue can move while he decides.

**Band 3 comes before the features because it is cheaper and because it is his ask.** Four of its five items are one
change each on screens that exist, and the session that produced them came with the numbers. The features below are
larger, and one of them (Sub-GHz receive) changes what the device is rather than how it looks.

**The comparison is a block, not an item.** He asked for the gap list first and it is being researched. Inventing
its contents here would put a list of imagined features above the work the audit already proved is needed, which is
exactly the order he has asked us to avoid: improve what exists, then add one thing that serves it.

**What this re-cuts.** The four-phase queue was ordered by feature area. Phase 1 closed; phase 2 delivered the audit
and the reference, and its contents are now bands 1 to 3 here. What was phase 3 (security and provisioning) is items
14 to 18, and what was phase 4 (the card) is item 25. The phases are not replaced as a record; the order inside and
between them is what changed, because the audit turned up design work that no phase owned.

---

## The instruments that lied this week

- **A count matched against a glyph that meant something else.** The sheet's lock screen carries `filled: 2` of four
  dots, and the comparator scored it as present because the page's keypad happened to draw a key labelled `2`. Two
  numbers that mean different things, counted as one. Fixed by recording the page's own numbers as named fields in the
  frame record and comparing field to field; a sheet count with no page field is now red rather than absent, so a page
  that stops recording its count cannot go quiet and read as passing.
- **A file copied between two trees that are not the same file.** The renderer's `main_render.c` on `main` and on
  `ui/sheet-launcher` are different variants: the branch carries scenes (the gauge cases among them) that main does
  not. Carrying a change across by copying the whole file replaced the branch's renderer with main's, and the sweep
  then failed `check_gauge` with "0 of 8 cases came back" - which reads as eight broken cases and was really a binary
  that no longer contained the scene. The number collapsing to zero was the tell. The rule: carry a change as a hunk
  applied to the target file, never as a file copied over it, and when a count goes to zero or to all-of-them, suspect
  the instrument before the subject.

Every one of these produced a reading that was wrong in the same direction - it said the product was fine - and each
one is written down so the next probe is asked the question it cannot answer instead of the one it can.

- **A probe that reads the page before the deferred click lands.** The two probes written for the hold read the page
  identity immediately after the gesture and saw the launcher, which is what a working hold looks like. The click
  arrives a couple of seconds later. A reading taken before the thing it is reading about cannot fail.
- **A probe that does not set up the state the defect needs.** The same two probes held the knob on a fresh launcher,
  where the ring rests on the footer object and a hold opens nothing at all. With one detent first - ring provably on
  a tile - the browser opens an app. The probe was not wrong about the launcher; it was asking about a place where the
  defect has nothing to land on.
- **A measurement taken on a page reached by the gesture under test.** Hold back was being used to return to the
  launcher between readings, so a tile opened underneath and the next reading was of a page nobody had chosen. This is
  why the launcher-turn reading of 08:05 was wrong twice over.
- **A gate that counts its own input and passes at zero.** Covered by Q716 and Q709; named here because it is the same
  failure in the tooling rather than in a probe.
- **A probe built on a stub that cannot interleave two events the way the board does.** The hold probe now drives a
  detent, reads across the deferred click, and still sees the page unchanged, while the browser opens the first tile.
  The stub is not missing the event - hb_input_indev.c's encoder_read_cb maps `pressed` going false to
  LV_INDEV_STATE_RELEASED and LVGL clicks on that, so a release-edge click is representable in the harness. What the
  harness cannot yet do is interleave a page rebuild with a press in flight: hb_ui_back() on the launcher rebuilds it
  while the press is still down, the harness processes the deletion before the release and LVGL drops the click, and
  the module processes the release after the rebuild so the click lands on the first tile of the new launcher. This is
  the first of the five where the instrument lied by construction rather than because the operator asked the wrong
  question, and it means a probe for this class has to drive frames in the module's order, not merely drive the same
  input.

---

## How this queue stays true

The queue is worth nothing if it is a snapshot. New findings are landing faster than they did this morning, and the
order has to survive them without being re-argued each time. Three rules:

- **Every documented route gets asked whether anything reaches it.** RECOVERY.md and the console list name routes an
  operator can take; twice in one document the answer was "one exists and nothing reaches it" (`hb_config_erase()`
  with no caller, and an SD card the tree does not have). When either is revised, the question is asked line by line
  and the answer written next to the route: the function that implements it, or the sentence that says the route is a
  workstation one.
- **A new finding lands in the band it belongs to**, with one line saying which band and why. Nothing is appended to
  the top by default: the top is for the things that make the rest cheaper, and a defect that does not do that goes
  where its class goes.
- **A finding moves up only if it changes what the device claims** (a gate that cannot see, a record that cannot say
  who wrote it, an effect the gate does not decide) **or if it blocks an item already in the queue.** Everything else
  waits in its band, or in band 6 as verification owed.
- **The base line at the top moves with the tree.** The date and the commit are part of the document, and the moment
  they are stale every hash in it is a claim about a tree nobody has.

The register stays the authority on what is open; this file is the order. When they disagree about a row's state,
the register wins and this file is corrected.

---

## Band: his decisions

| # | the question, in his words | what the code does today | what each answer changes |
| --- | --- | --- | --- |
| 14 | does the device get a provisioning station? | `tools/station/` is a README and nothing else - no station file exists in the tree or on any branch; a token minter exists at `host/tools/hb-token-mint.c` and `test_scope_install_e2e` installs a token it signed, so the verifier is proved end to end and the signing key is a test key | yes: item 15 (signature on the head) and item 18 (where the key lives) become buildable, and the token path can be shown end to end. no: the token stays a verifier with nothing to verify, and the evidence chain stays recomputable by anyone holding the card |
| 16 | does a remote write to the card need a scope token? | `/put` needs the management token the device shows on its own screen; `CARD_WRITE` is recorded, with the proof string "ungated: management token" | yes: `CARD_WRITE` is wired as a gate (item 11) and a card write needs an operator, a scope and a window. no: the record says a write happened and cannot say who approved it |
| 17 | what exactly does the Evidence button record? | one fixed sentence to one fixed filename; a second press answers "already in the case" | it fixes the artifact's kind and fields, and gives item 4 something to read back |
| 13 | whether the first unit burns the fuses, which is the burn policy | unset; development units stay unencrypted, and the eFuse decision cannot be undone on a unit | it decides whether the provisioning ceremony is a build step or a bench procedure |
| - | the lawful-use statement and legal review | `docs/LAWFUL-USE.md` exists; no review has happened | nothing in the queue depends on it, but nothing may be sold before it |

My recommendation on the first, and the reason: **yes, the minimum station**, because until one exists no signed
token has ever been produced, and a verifier with nothing to verify cannot be told apart from a demo. It is also the
only place the head signature can be made real. The minimum is small: sign, verify, print a provisioning record.
That is a recommendation, not a finding; the register does not pick for him.

---

## What is deliberately not in the queue

- **Flipper Zero support.** It is an STM32WB55 part, not an ESP32; supporting it is a port of the core and the UI,
  not a feature. Out of scope, and stated as out of scope in `docs/PHASES.md`.
- **The refused classes.** Deauth, evil portal, beacon spam, BLE spam, credential capture, phishing templates,
  impersonation, implants, masquerade. Refused by the register before any other input is read; they are shown as
  refused rather than omitted, and they are not queue items.
- **Deferred with a reason, not a date.** NFC write and emulate (behind the hardened loader), 125 kHz RFID and
  iButton and 1-Wire (hardware this board does not have), Bad USB over native USB, U2F, Ethernet, and scripting
  (a script runtime is a permission bypass until there is process isolation - D38).
- **Wi-Fi injection and true monitor mode.** Not available on this part. A hardware limit, not a policy.
- **Frame proofs a stranger cannot check.** 26 open rows rest on a frame, and no frame is in the clone:
  `evidence/frames/` is not tracked, so a reader can reproduce a frame by re-rendering the tree but cannot
  check one the way the seal is checked. Stated as a limit, not planned: making it checkable means committing
  a frame set with its own manifest and a rule that reads it, and that is a change with its own cost.

---

## The top of the list, if he reads nothing else

1. **Done: the gate that refuses a zero-byte file** (item 1, at `5ae318e`, `make empty` called first in the sweep,
   red on a planted file and green without it).
2. **The record's identity** (item 2), which is what is next: a unit id and a unique case id, because nothing written
   before them can be attributed to a device or an engagement.
3. **A record for every refusal and every failed write** (item 3): the case file is the product, and a refusal
   nobody wrote down is a decision that happened and a record that did not.
4. **A runner that can read widget state** (item 7): it moves Q266 closed, Q299 closed and Q306 from frames to assertions, and it
   is what a closed finding and the four state-carrying GUI patterns are waiting for.
5. **The 135 px rule** (item 8): fifteen pages already lose a row and now say so; the rule stops the next twenty.
6. **A gate that fails when a registered string is shortened** (item 9): five strings reach the glass cut today and
   the checker passed 66 of 66 while a 135 px paragraph sat in 89 px, because it asked about a row and the thing was
   a tile.
7. **The effects the gate only pretends to decide** (item 11): until radio transmit, card write, IR transmit and
   erase are wired to the gate, the token and the station have nothing to authorise.
**31. A radio owner on the two small panels, as a design choice.** `him` **State:** open.
The owner indicator renders on 4 of 88 frames and is absent from every frame on cardputer and t-embed-cc1101; on
t-embed the defense band and the Wi-Fi Lab band are pixel-identical. The board the selector builds for shows no radio
state at all. An indicator that exists in code and renders nowhere on the board we ship is the same shape as a path
that is gated and that nobody can walk, which is why this is not a note.
He asked for the smallest option that puts a radio owner on a 170x320 band, with the cost in band width, rather than
a choice made for him. That measurement is the work: two or three candidate placements, each measured against the
170x320 budget (25 px status band, 18 px header, 14 px footer, 89 px of content at 240x135 per the earlier
measurement), and what each costs the band it sits in.
*Why here:* it needs his decision, and nothing in band 1 waits on it.

### Band 3: the GUI/UX session (his third ask)

The plan for this band is `docs/REDESIGN.md` - the page shape, the input model, what is deleted or merged, and the order
of work with what proves each step. Its opening claims were corrected against this tree before it landed: every
application page draws exactly one back control, 84 of 85 frames inside the group the dial moves through, with recon on
four boards as the exception `back-path` reports and Q638 owns.

The session's own numbers, from 88 rendered frames and the harness's layout record, cut this band differently from
the pattern list: at 240x135 the content area is 89 px, which is four 20 px rows, and the pages are written as if it
were taller. Where the reference's patterns overlap the four decisions below, these replace them.

### Band 4: the build's own instruments

**32. The render binary is rebuilt whenever a source it names changes.** `tree` **Done at `ec9ea75`.** **State:** closed @ ec9ea75.
The host render binary could be older than a source while make said "up to date": `hb_evidence.c` is not in the
hand-written `SRC_HB` list because the host build stubs what it needs, and the freshness guard in `main_render.c`
compares the binary against the whole component tree it would name. So the guard refused to render, which is right,
and the gate went red for a reason that had nothing to do with the code under test. The link now depends on every
`.c` and `.h` under `components/qareen` and `host`, so editing any of them relinks; the guard is unchanged.
Proved both directions: before the change, `touch components/qareen/src/core/hb_evidence.c` left `make -n render`
saying "up to date" and `./render apps` exited 3; after it, `make -n render` plans the link, `make render` produces a
binary newer than the source, and `./render apps` exits 0.
*Why it is a row and not a note:* two gate runs went red on it, and a red gate that is the build's own fault teaches
the reader to distrust the gate.

**33. The press that begins a real case.** `tree` **State:** closed @ 1aec5c1.
`hb_evidence_init()` generates a case named "unassigned" when the store holds none, because nothing in any build calls
`hb_evidence_case_begin()`. That was a stopgap that needed a caller and now has one, but the product still has no way
for a person to say which case this is, so every record on every device is filed under the same name. Two halves, and
neither is optional: an operator can open a named case from the glass, and a device with no case open says so in those
words - on the mission page's Case row and in the console's case line - rather than presenting "unassigned" as a name
that happens to have been chosen. A pass looks like this: an operator names a case, the next record carries that name,
and a unit that has never had one opened reads as no case has been opened, so what is recorded here is not yet filed
under one.

**34. The first action button in the tree.** `tree` **State:** open.
The case-lifecycle surface is the console, because on a cyberdeck the person who begins a case is at a prompt. A press
on the mission page is still worth having and it is a UI framework decision rather than a corner of item 33: nothing in
the firmware draws a button today - `lv_button_create` appears in no file under `components/` - so the first one sets
the pattern every later press copies: where an action sits relative to the rows it acts on, how it reports a refusal,
what it looks like when it is unavailable, and how a frame proves it. A pass looks like this: a button on the mission
page that begins a case through the same entry point the console command calls, drawn on all five panels, with a frame
showing it enabled, disabled and refused.

**35. a closed finding: the log file that could not be opened is silent on the page.** `tree` **State:** closed @ c3e9ef3.
Closed on the replay the row asked for. The fix is `42d82a8` - this row named `a7e2313`, which is the terminal page
commit and not this fix - and its proof had run by hand in a scratch copy. `host/tests/test_log_openfail.c` puts a
directory where `logs/system.log` goes so every open fails, then asserts the count, the ring's one line, the page's
word and the recovery. The word was an if-chain inside the Logs page, reachable only through a frame; it is
`hb_log_state_word()` now, read by the suite - corrected 2026-12-21: this said "drawn by the page", and no page draws
it, so the function is kept alive by its test alone and the callers gate lists it among the seven with no caller outside
its own file. Red first: with the guard in `hb_log_persisting()`
removed, 2 of 10 checks fail - persisting true and the page saying "on" - and 10 of 10 pass with it.
*Why here:* it is the same shape as the rest of this band - a state the device can be in that no surface reports - and it
sits behind the format half of 5b rather than in front of it.

**36. a closed finding: the fit still records a change on the state-hidden item, the compact step.** `tree` **State:** closed @ 098c4ff.
Closed on the measurement the row asked for: the fit skips an item the state already hid, and `host/tests/gate_strip_owner.py`
walks each board's bar 160 px narrower and back, then reads the mark's state at the final full-width refit. 5 of 5 boards
report `owner_hidden=1`; red on the first fix at `ec0fa91`, where cardputer reports `owner_hidden=0` and the renderer
refuses the frame.
*Why here:* the measurement exists and the fix is small, but it is not tonight's work and a row is cheaper than a note
that the next reader would have to reconstruct.

**37. The 49 fields nothing reads.** `tree` **State:** open.
Item 4 closed at `9952795` as the rule: the inventory declares its own counts, the gate refuses a rise in `none` or
`unknown` and a fall in `device`, and the `device` column is checked against the source rather than believed. This row
is the debt that rule froze and did not pay - 34 fields classified `none` and 15 `unknown`, from
`host/tests/field_inventory.txt` at `9952795`. Each one is either given a reader, removed from the record, or kept with
a reason that says why a field nobody reads is still worth writing. Triage with the audit's field table as the spine,
the way item 4's inventory was, and let the counts line come down as they are resolved: it can only move in that
direction.
*Why here:* it is the same product claim item 4 is about, one level down, and the rule that stops it growing is in
place before the work starts rather than after.

**38. `test_scope` failed once in the sweep and passed alone.** `tests` **State:** closed @ a771285.
At `0e165e6`, in the first full `bash host/tests/push.sh` after the empty-gate-set change, `test_scope` failed inside
the 56-suite sweep and passed on its own immediately afterwards: 17 passed, 0 failed, both times, with nothing changed
between the two runs. It is the suite that reads the clock, and the run before it had 33 gates and 55 other suites
compiling in the same call, so the reading is a timing flake under load - but that is a reading, not a measurement,
and this row exists because a red that goes green unexplained teaches the next person that red is sometimes nothing.
Settled, and it was not load. Reproduced by running the suite in a loop: 1 failure in 200 runs, then 2 in 600, both
on the same two assertions, and the two outputs differ in one word - `ASM-0002 expired` against `ASM-0002 closed`. The
cause is `hb_scope.c` reading `esp_timer_get_time()` and the host answering with the live monotonic clock, so a
zero-length session expires at the millisecond it began and whether the read landed in that same millisecond was up
to the machine. Two fixes, both in the suite: the boundary case waits 2 ms past the boundary before reading, and the
`hb_scope_end()` case now runs on a scope that has not expired. 300 runs, 0 failures.

The asymmetry of the wait is why it is two milliseconds and not zero: waiting can only make the read later, and load
can only make a monotonic clock advance further, so the fix is safe in the one direction that matters. A bound that
load can cross in either direction is a bound that will cross, and the next person tempted to tighten this back to
nothing should read that first.

"Expired" and "closed" being two sentences for one page is the more interesting half, and it is the same shape as the
two refusals that shared one sentence: the suite asserted one of them while the page could say either, so which
sentence existed depended on a race nobody had written down. Both are now reached on purpose, which is what a suite
is for.

**39. No suite can install a signed token, so two refusals cannot be told apart.** `tests` **State:** open.
`test_gate_out_of_scope` drives the real gate and asserts the record for a refused target, and it says in its own
header what it cannot reach: `hb_scope_install_token()` verifies before it installs, so a suite without the signing
fixture `test_token.c` carries has no valid token, and without one the scope row refuses before the target is looked
at. Two sentences that are different facts read the same from there - "outside the token's network" and "no token at
all". (The row for an effect that acts on a target and was given none, `HB_GATE_REFUSED_NO_TARGET`, is not part of
this gap: it was unreachable on the device too, because the register refuses every effect that needs a target, and it
was removed under a closed finding with a coupling assertion in its place - see DECISIONS.md.) What closes it: the signing fixture lifted into something a second suite can link, then the two
cases asserted against a real token. This is also the fourth stub line's exit condition in `stubs-allowed.txt`.

**40. A two-phase checkpoint: the device writes the head, the station returns a signature.** `tree` **State:** open.
Item 5b's format lands as a one-shot blob: the station signs, the device validates and writes, so a card is never
checkpointed until a station has seen it and the window between a head being written and its signature arriving stays
open. That is the right model now - the device records and the station attests, the chain is intact on the card at all
times, and an unattested chain should look exactly like one. This row is the round trip that closes the window: the
device writes the head, the station returns a signature for the device to append. Its cost is a second write path on
the evidence path, a station that answers, and a state in which a head is on the card with no signature - which the
reader must name rather than call unsigned. It waits for a station that answers, not for effort.
*Why here:* it is the only thing that closes 5b's window, and writing it down now keeps it from being rediscovered as
a flaw in the one-shot blob.
**41. FAT gives no directory fsync, so a checkpoint rename can be lost after the data lands.** `card` **State:** open.
Item 5b's writer writes through a temporary name and renames, which guarantees "never a half checkpoint at the final
name" and does not guarantee "the checkpoint is durable": FAT on this card has no directory fsync, so the rename can
be lost after the bytes are on the medium. The mitigation today is the reader's verdicts rather than durability - a
short file is unreadable, an absent file is unsigned with the absence proved, and neither is silent. This row belongs
to the card workstream: it is a constraint the card work inherits, and the person doing that work should not have to
find it in a format document.
*Why here:* the card work is where a filesystem-level answer would come from, and nothing in the format can supply one.
**42. The sweep is not in the push set, so a check that lives there does not run.** `tests` **State:** open.
Checks that live in the sweep never run on a push. `push.sh` derives its fast set from the Makefile's `GATES` block and
excludes three entries, and only one of them is skipped: `sweep` is not run by a push at all; `device-build` is excluded
from the set and then run by `push.sh` itself as its own step; `protected` is covered by the Makefile target of the same
name. So the defect is specific to checks whose only home is `sweep.sh`, and a row that said "anything outside the gate
list" would send the next person after a defect that is not there. This is why the
owner mark needed a gate of its own in the fast set (`098c4ff`) rather than the check inside the sweep. Two options,
with their cost: promote the frame checks that can catch a regression into the fast set, at the price of building and
rendering per board on every push (5 boards at about a second each today, and it grows with every check promoted);
or join the sweep to push, at the price of the whole 24-frame render per board on every push (about 90 seconds today).
Until CI exists there is no third option, and CI is blocked on a question only the owner can answer.

**43. Twenty-one checkers have no negative control.** `tree` **State:** open.
`host/tests/negative_controls.py` keeps `UNCONTROLLED` for the builder's checkers that have never been watched fail: applayer, callers, caps, cbmc, codes, console, device_compile, empty, fonts, frames, hooks, names, prints, protected, queue, reach, release, removed, stubs, tests, ungated. The list may only shrink. Each leaves it with a plant that turns the checker red on a copy and the tree green, not with a decision. Some need a build in the copy (the runner already rebuilds the render harness for rostate and the typed gate).
*Why here:* behind row 13 and its successors, at the end of the build's own instruments band. A checker nobody has watched fail is not evidence, and this harness has been red and ignored once already.

**44. The caller gate is red at HEAD and nothing runs it on a push.** `tree` **State:** closed @ 4899789.
**Closed at `4899789`, his decision: join the fast set.** `callers` is in the Makefile's `GATES` block, so `push.sh` runs it. The fifteen uncalled definitions are in `host/tests/callers-baseline.txt` by name, each with the row that closes it (11h, 11p, 11q, 11r, 35, 5b, and nine that no row owns yet, found by this row). The ratchet was already in the gate and is unchanged: a name not in the baseline fails the push, and an entry that gains a caller must be pruned. Shown red first on a planted `hb_probe_uncalled.c` (1 new of 577), green on the tree (576 definitions, 85 on the baseline).
`make -C host/render callers` exits 1 at `33e781a`: "15 new of 576 definitions", the fifteen being
`hb_ui_back_control`, `hb_bootanim_colours`, `hb_display_input_init`, `hb_gate_record_fields_from`, `hb_event_unsubscribe`,
`hb_trust_replace`, `hb_sys_date_str`, `hb_boot_fault_result`, `hb_effect_record_drops`, `hb_effect_drop_name`,
`hb_effect_record_build`, `hb_log_persisting`, `hb_baseline_set`, `hb_ckpt_verdict_name`, `hb_evidence_checkpoint_write`.
Those are the open rows 11p, 11q, 11r, 11s and their siblings, so the gate is red by design right now: it measures work
not done. It is not in the Makefile's `GATES` block, so `push.sh` reports "gates 46 of 46 ok" over a tree whose caller
gate is red - which is row 42's class, a check whose home decides that it does not run.
The decision it needs: either the gate joins the fast set and its baseline carries the open rows until they close (a
baseline that shrinks, like the closed-cited one), or it stays out and a push prints its count so nobody reads 46 of 46
as "the tree is clean". Registering it is what this row does; the choice is the owner's.
*Why here:* it is the build's own instruments band, and a red gate nobody runs is worse than no gate because it reads as
coverage.

**45. A band can be taller than the ink it draws, and no frame rule says so.** `tree` **Done at `1867a021`.** **State:** closed @ 1867a021.
Row 11v closed a header that reserved two rows for a line and drew one in them: on the 170x320 panel the axes row was
34 px holding 15 px of ink, a 19 px band under the pill that read as a design gap rather than a defect. Nothing failed
on it; it was found by looking at the frame. The numbers the rule needs are already in the record: each text entry in
a frame's `.layout` carries its box (`y1`..`y2`) and `sh`, the height its own content needs once wrapped, so the 170 px
frame says box 29 and `sh` 15 for the same line. What the rule does not have is its threshold: a glyph's box is a line
height and its ink is 1-2 px shorter on every frame that is green today, so the slack that is rounding and the slack
that is a band nobody filled have to be separated by measuring the frames the sweep already renders, not by choosing a
number. That measurement is this row's work, and until it exists the rule would either fire on every frame or on none.
*Why here:* the build's own instruments band, next to row 42: a checker that lives nowhere does not run, and 11v's band
was the kind of thing the frame checker exists to catch.

**The measurement, and the rule it gave.** At 5e4b75e6571d (315 records, 5,221 text entries) box minus ink is -1 for
5,084 entries and 0 for 4: green is a box one pixel shorter than its ink. The rest sit in two clusters with nothing
between them and they are different things. `t-embed` wifi: 'NOTHING SEEN' box 96..127, 31 px for 16 px of ink, every
other entry on the page 14-18 px - one row twice its siblings' height, a band. `cardputer` home: 'WHAT IT NEEDS' box
98..119, 21 px for 16 px of ink, and 'WHY' on the same page also 21 px for 16 px - the same padding on every instance of
the same kind, not a band. So the rule is a property of the page: an entry is red when its box exceeds its ink by more
than the padding (5 px, the padding cluster) *and* clears that page's median box by 8 px. Two guards: a page under 8
text entries is NOT RUN for the rule and named, never a pass or a fail; a red names the entry, its box and ink, and the
page's median with the number of rows it is over.

`host/render/check_bands.py` is that rule and the `bands` gate, with those two shapes as its selftest (the 31 px row must fire, the 21 px
headings must not, the two-entry page must be NOT RUN: 3 cases). Run over the sweep at 5e4b75e6571d it judges 261
records, NOT RUNs 54 for too few rows, and reports **93 entries** - every one of them 'NOTHING SEEN' at box 31 px for
16 px of ink, on 36 pages across the boards (mission, wifi, defense). That was a real band on the glass and it is closed at `1867a021`: the axes text is decided once in the budget, the band's
height follows that answer, and the draw path corrects it once where the measured rows disagree - fold when the words
need more rows than they got, give the difference back to the content region when they need fewer, and the short words
when the give-up order took the line away. The first attempt is in `docs/ITEM-45.md` with why it broke E4 on cardputer
and what that taught. After the fix: the sweep reads 350 frames 0 failed, the rule reads 0 bands over 315 records, and
the `bands` gate runs it on a sweep of its own.

**46. A run hands its checks a directory it created and named, and the check says what it found there.** `tree` **State:** open.
Four times in one night the same shape turned up: something exists and is not looked for where it lives. The sweep
drives `./render-crypto` while its staleness guard asked `make -q render`, so 350 frames were written by a binary built
before the change and reported as current. A hand run read `/tmp/hb-render/t-embed`, three hours old and not the
sweep's output at all, and told a confident truth about another commit's frames. The provenance to catch the second is
now written by the renderer (`HEAD` beside `frames.txt`, holding the build's commit) and printed by
`check_hidden_content`, but the directory question is bigger than that file: the sweep writes to
`${HB_SWEEP_OUT:-${HB_OUT_DIR:-/tmp/hb-render}}`, the runner hands gates a directory keyed by tree, and two of the
five frame readers build their own (`/tmp/hb-hc`, `/tmp/hb-applayer-provisioned`). The rule this row exists to make
true: a run hands its checks a directory it created and named for that run, the check prints the head and the time it
found there, and a directory that cannot say either is refused rather than read.
*Why here:* the instruments decide whether every frame number in this document means anything, and the two patterns
that already do it right are in the tree to copy.

**Where it stands.** `host/tests/framedir.py` is the one place now: `describe()` reads the directory's HEAD and the
newest frame's write time and prints both, `handed()` returns the directory the run gave the check or prints NOT RUN, and
it refuses a directory with frames and no HEAD, or a HEAD and no frames. The time comes from the file system because the
renderer's own clock is the harness's fake one - it stamped 1970-01-01T14:07 for a frame drawn on 2026-12-13, so a
stamped time would have been a lie in the record.

Ten readers go through it: `check_hidden_content`, `check_ui_copy`, `check_refusal_reason`, `check_app_scope`,
`check_operable`, `check_input_model`, `check_frames`, `check_rostate`, `check_arabic_shape` and `check_back` (which
exempts its own selftest by `HB_BACK_SELFTEST`). The five that still named a directory of their own are fixed:
`check_repaint` and `check_back_path` now render into a directory they create under the one the run handed them
(`$HB_OUT_DIR/repaint`, `$HB_OUT_DIR/backpath`), `check_hidden_content` and `check_input_model` have no literal default
(an unset `HB_FRAMES` means `check_input_model` draws its own set, which it already did), and `repaint_proof.sh` no
longer deletes from `/tmp/hb-render` - its two cleanup lines were deleting from a directory the probe did not write into,
so under the runner they deleted nothing and left the probe's frames where `check_ui_copy` reads screens.

`host/tests/check_frame_dirs.py` is the gate that holds both directions: a file that reads frames may not name one
(19 readers read, counted), and a gate command or shell wrapper may not delete inside a `/tmp` directory it does not
create or hand to a writer (122 gate commands, 9 shell files). Its `--selftest` plants both shapes and requires both
reported; run against the pre-fix files from 4dfb5343 it names 11 defects, including all five lines above.

**The back-path audit now earns a gate.** `host/render/check_back_path.py` was run by nothing and failed by hand: it
rendered with the plain binary, so `ble`, `defense` and `csi` on every board took a gated effect the plain build cannot
verify and came back a refusal counted as a page with no back control - fifteen pages of a green that never ran. It
measures one thing no other gate measures, the `back.in_group` reach question across every app on every board, so it
gets the binary and the fixture instead of leaving the tree: `render-crypto` is required (no fallback to the plain
binary, which is how it lied), each board's own image fixture is planted through `manifest_fixture.py` as the sweep does,
and it runs as the `back-path` gate - 85 app frames on 5 boards, every page one back control, with `app-recon` named as
the reach exception Q638 owns. Nothing on this item is open now.

**75. A producer for the running image's digest.** `tree` **State:** open. Two HAL functions (the running app image's size,
  and a chunked read of the running app partition) and one SHA-256 pass at boot, compared with the manifest's image_hash
  through the hb_manifest_check_image() that already exists. Device side is esp_partition_find_first on the app partition
  plus esp_partition_read, the pattern hb_hal_storage.c already uses for the data volume; host side is a .bin named by an
  environment variable so the path is frame-verifiable and a test can plant a wrong image. The hash runs before the UI
  draws and the verdict is cached, so no page ever has to say "measuring". The boot cost is a measurement to take on a
  board, not a number to guess, and it is the number that decides whether the page needs a waiting state at all.

**76. A signer for the manifest.** `tree` **State:** open. Hash the .bin, fill image_hash and image_size, sign with the
  manifest key, emit manifest.bin and manifest.sig. Nothing in the tree builds a manifest outside host/tests/test_crypto,
  so today no real image can be provisioned at all. Small tool; it has to live where the release image is built.

The eFuse question (Secure Boot v2) is not an item. It is irreversible on the owner's hardware, the standing rule forbids
it, and it goes to him as a decision with its trade against a working hash path once items 75 and 76 work - not before.

Ordered 2026-12-08 against the tree at `7aa811e` (the archive that carries Q279's write-up on top of Q302 closed); the state
below is the head at `dba5098`. Line numbers in the audit were read against the earlier commit, so a hash in this
file names the tree a claim came from, not the head. Two items closed while this was being written and are marked in
place rather than deleted: item 1 at `5ae318e`, and Q307 at `d630462`.

This replaces the four-phase queue that used to live at this path; that document was a working note and is not in the
repository (`6a37803f`), and its rule for choosing a fix (write the candidates, compare them on the same
four criteria, record the losers) still governs every item below.

The queue is not a list of defects. It carries four kinds of work that were living in different places: the audit's
open rows, the design work the audit says is not a defect, the features the firmware does not have, and the three
things he asked for this morning (the comparison, the evaluation, the GUI/UX session). The GUI/UX session came back
with 88 rendered frames and the harness's own layout record; its findings are item 9 and band 3.

**Where the defect base stands.** The register holds 159 open rows at `a7e2313`, counted from the audit's ledger
and mirrored in `docs/AUDIT/register-open.txt`. An earlier version of this paragraph said the register was down to
twelve open at `fef49e7` and that the rest of the base was closed and evidenced; that sentence was false when it
was written and it is false now. The table below is not the state of the base: it names the few rows the bands in
this queue depend on.

| row | state | what it is |
| --- | --- | --- |
| a closed finding | narrowed, not closed | the decision is proved; the path from a state hide to the glass is not, and its own plant did not reproduce |
| Q279 | open, hardware | every log line is `fprintf` then `fflush` inside the mutex, on the same card the record needs; unmeasured on a card |
| Q303 closed | residual | the files page is measured in both directions; Defense and Terminal have the count row but no fixture fills their lists, so two of the three surfaces have no frame |
| Q282 closed, Q299 closed | verification owed | open because the auditor has not re-read them yet, not because they are believed wrong |
| bare archive | 15 of 20 suites | until `make vendor` runs; loud and therefore honest, and it belongs in the docs as the first step after a fresh unpack |
| the two gate holes the evaluation found | already in the queue | E3 and E5 asking about a row where the thing on screen is a tile (item 9), and the intro frames being byte-identical in the harness (the note in band 3) |
| Q307 | closed at `d630462` | the stat row that wrapped out of its column; the head asserts the value column in all three source states on every board, and the auditor's own doctor of the box makes `check_layout` fire. Item 10, kept in place |

Everything else in the register is closed and evidenced. The audit is still reading faces nobody has read, so this
list will grow; the queue is built so new rows land in a band rather than at the top by default.

**The three tests that set the order.**

1. **Does it make the work after it cheaper?** A gate beats a check, a rule beats a fix, a boundary decided early
   beats one retrofitted, and a harness that can see beats a frame that has to be looked at. The layout rule for the
   135 px panel stops the next twenty pages from each being their own finding; the record's identity spine is
   cheaper now than after the station and the signature exist.
2. **Does it need him, or a card?** Then it goes to its own band and holds nothing else. Those two bands are at the
   bottom, and nothing above them waits on them except where the dependency is real and named.
3. **Does it protect a claim the device already makes?** A device that writes the word "record" has to be able to
   prove what it recorded. That is why the record work outranks the feature work.

---

**77. The hold class, under a gate: a driver for `./render holdclass`.** `tree` **State:** open.
`./render holdclass` is the probe behind Q638's pixel measurement and it is not a gate. Run bare it prints
`indev=none|reads=0` and `the first card received: clicked=0 pressed=0 ... last=none`: no input device is read, so
nothing is delivered, and every line it prints is true of a harness with no knob. A probe that cannot fail is not an
instrument, and one outside the set is not read at all - the same shape as the back-path audit before it was wired.

What the probe measures, and it is worth a gate: the ring is parked on a launcher card that is not the first, a press is
held past HB_HOLD_MS so the hold fires `hb_ui_back()`, the launcher cleans and rebuilds itself inside the press's own
dispatch, and the release then lands on whatever took that card's place. On the unfixed tree the first tile opens - the
page nobody pressed - and the probe names the tile it parked on and the page that is up afterwards, so a wrong park reads
as a wrong park rather than as the defect.

The step: a driver that delivers the press, the hold and the release through the harness's own indev on every board with
a panel, so the probe's own lines become evidence; then a checker that asserts the class - the first card receives the
hold, and the page afterwards is the page the press began on - and a gate line for it in GATES.

**The proof is both directions, the same test every other gate in this set carries.** Green on the tree; with the fix
planted out - the launcher rebuilding inside the press's own dispatch - the checker exits non-zero and names the page
that opened instead of the pressed one. A plant that cannot make it fail means the driver is not delivering the press,
and the gate is a line that reads green over nothing.

*Why here and not earlier:* the driver and the checker are new harness surface, and the queue's own rule puts them
behind the sheet work rather than ahead of it. Nothing else waits on this item; Q638 stays open until the class is
measured rather than described.

**78. The sheet branch carries a different harness, not a patch on this one.** `tests` **State:** open. The template
lands by rebasing nine Q715 commits (`fc059ed7..2bcbb9f4`) onto main, and what is left behind is a second harness.
The merge-base is `0d50f06f`, and `ui/sheet-page-template` carries 59 commits and 62 files since then, +2174/-805.

The shape, measured on the merge attempt at `adaa35bc`: main keeps the sweep loop inline in `main()` and added Q769's
named-scene filter inside it, while the branch extracted that same loop into `run_scenes(bool reverse)` and calls it
twice. main has no `run_scenes`; the branch has neither `settings_notes` nor `hold_radio_from_env`; both sides inserted
their new functions at the same point, which is why the conflict in `host/render/main_render.c` is one 367-line hunk
and a second of 157. The branch's Q704 `teardown_check` and Q707 settings-ring check appear six times in its copy of
that file and zero times in main's. `sweep.sh` is the one clean resolution: the branch's Q709 line ("rendered: N
board(s); not applicable, no panel: X") is the newer intent and is the line that printed the branch's 315 frames.

*Why this is its own item:* two instruments for one claim is the defect this queue has been closing rows about. A
claim that needs one of the branch's instruments is a gap on main, not a reason to import a second copy beside main's
own. So this item closes when each of the branch's harness changes has been either re-expressed on main's structure
and proved by its own sweep, or shown to be superseded by an instrument main already has, with that reading quoted
per claim. It does not close on a merge that applies.

**79. A landing does not say how much of main's work the branch has not seen.** `tests` **State:** open. Two long-lived
branches diverged from `0d50f06f`, and the only reason the second one's losses were found is that somebody counted them
by hand: `ui/sheet-page-template` carries 59 commits, deletes nothing that the base had, and still has not seen most of
what main did while it was away.

The measurement, which is cheap and was done with `git diff -U0` and `git show`: for each file that changed on both
sides since the base, the lines main added (20 characters or more, so braces do not count) and how many of them appear
in the branch's copy. On `2bcbb9f4` against `ce7ee728`: 17 shared files outside `docs/`, and `host/render/main_render.c`
62 of 791, `hb_ui.c` 51 of 269, `sweep.sh` 2 of 118, `app_terminal.c` 3 of 112, `app_wifi.c` 2 of 93, `hb_hal_host.c`
1 of 56, `screen_settings.c` 4 of 55, `screen_home.c` 2 of 43, `stubs.c` 1 of 21, `hb_widgets.c` 5 of 18, and eight
files at 5 or fewer. Beside it the symbol test: 43 names main has and the branch does not, and zero of them in the
base, which is what tells a deletion apart from work the branch never saw. `screen_home.c` is why both tests are
needed: no symbol was lost and five strings were, including `NO TURN` and `PAGE 1 OF 5 - 13 APPS`.

*What it closes on:* a check that takes a branch, a base and the landing's audit document, prints the per-file table,
and exits non-zero when a shared file has added lines the branch has not seen and the audit records no outcome for it -
ported, or superseded with the reason. With its negative control: a plant that drops one line from a branch's copy of
one file makes the check fail naming that file and that line, and restoring the line makes it pass. A check that only
prints a table is a report, and the queue has enough of those.

**80. A frame can hold two texts in one space and the sweep reads zero failed.** `tree` **State:** open. Found while
porting Q834's refusal notice onto the sheet page. The strip was drawn at the content area's origin and the page's head
is drawn inside that area, so on `t-display-s3` the sentence covered the title, and after it was moved the body's own
first rows - `CONSOLE PIN` and `4 digits, on device` - were legible through it. On `cardputer` the short form and the
`CONSOLE PIN` label occupied the same pixels. The sweep over those frames read "315 frames, 0 failed".

The reason it could: the layout rules measure a row's label against the row's box, and a band against the panel's
capacity, and a page against its budget. Nothing on the frame compares one object's box with another's. Two texts in
one space is a defect a person sees in a second and no rule in the set can see at all, which makes it the shape of
defect that a green sweep is worst at.

*What it closes on:* a rule that reads the rectangles the frame record already carries and fails when two text objects
overlap on the glass, naming both objects and the rectangle they share. With its negative control: a plant that draws
one label over another makes the rule fail naming both, and the frame it was planted from passes when the plant is
removed. A rule that only reports overlaps is a report; this one has to be a gate line in `GATES`.

**81. The BLE half of Remote ID is not in this build, and the flag that would add it is unproved on this box.** `drone` **State:** open. ASTM F3411 carries Remote ID over BLE extended advertising, service data 0xFFFA, and `app_drone.c` decodes only the Wi-Fi transport. The three things it needs are measured in `docs/DESIGN/drone-watch.md`: `CONFIG_BT_NIMBLE_EXT_ADV` is not set in `sdkconfig` or `sdkconfig.sim`, `hb_hal_ble.c` handles `BLE_GAP_EVENT_DISC` and never `BLE_GAP_EVENT_EXT_DISC`, and `hb_ble_adv_t` keeps a service-data element's UUID but not its payload. The flag is one line and it turns a stack feature on for every board; what cannot be done here is seeing an extended advertisement arrive, because no board is attached to this machine.

The reason it is a row rather than a change: the device build would compile the flag and every gate would read green, and nothing in the set would have watched a real extended report reach the parser. That is the shape of claim this project refuses - a green from an artifact the sweep did not build, one layer down.

*What it closes on:* a board running this build hears a Remote ID advertisement over BLE and the page draws the row from it, with the frame from that capture beside the Wi-Fi one; or a decision that the Wi-Fi half plus the coverage line is the module, written in `docs/DESIGN/drone-watch.md`, at which point this row closes as a decision and not as work.

**82. A10's page waits on the CC1101's receive path, and the path is a register write the tree does not have.** `subghz` **State:** open. `docs/DESIGN/subghz-watch.md` measures it: the part is probed by reading VERSION (0x31) at `hb_hal_board.c:181` and the only helper beside it is `cc1101_read_reg()`, so the tree can ask the chip one question and set nothing on it. `hb_hal_subghz_status()` says so in its own words - "CC1101 answers on SPI, no receive path yet". Everything that makes a burst a burst (the demodulated envelope on GDO0/GDO2 in asynchronous serial mode, the channel registers for the three windows, the RSSI read while a burst is arriving) needs a write path, and a page drawn before it would draw rows nothing produced.

The reason it is a row rather than a change: it is a driver against a part that is on no board attached to this machine, so every gate would read green over a register sequence nobody watched arrive. A8's BLE half is the same shape one layer up.

**Partial work, and where it lives:** the half that does not wait for the radio was written and proved on 2027-01-02: the burst descriptor, the OOK/FSK guess from the envelope with an unclassified band between them, the log that keeps the first sighting of a fingerprint and the time of its latest repeat, the interval measured between the two, and the four-name learn table, with a suite of 25 checks at 0 failed. It is not in the repository - `check_callers` refuses nine public functions with no shipping caller, and the page that would call them is this row's subject - so it is held as a patch outside the tree and has to be applied with the page that draws it. Its own defect while it was being proved is worth keeping: the first log held only the first sighting and counted repeats, so a sensor repeating every 48 s measured an interval of 0; the log now carries the latest sighting per fingerprint as well.

*What it closes on:* `hb_hal_subghz_tune()`, `hb_hal_subghz_rx()` and `hb_hal_subghz_burst()` exist and are receive-only, a board with the part answers them, and a frame of the burst list drawn from that capture sits beside the empty one. The classifier, the interval estimator and the learn table are the half that does not wait: they are arithmetic on a descriptor and land as `hb_burst` with its suite.

**83. A12's microphone path does not exist, and neither does the effect that would name it.** `ultrasonic` **State:** open. `docs/DESIGN/ultrasonic-watch.md` measures three blockers: no I2S or PDM capture path anywhere in the tree, no microphone field in any of the six board manifests (though the T-Embed CC1101's vendor documentation names `BOARD_MIC_CLK 39`), and no FFT - no `esp-dsp` dependency and no `dsps_` symbol. The survey's own condition, "ship only after the mic response is measured", needs a board.

The effect the owner decided on 2027-01-02, `HB_EFFECT_ACOUSTIC_RX`, cannot land before the path does, and the reason is the tree's own rule: `check_effects` requires every effect in the enum to be decided at a call site (`hb_gate_check`, `hb_gate_check_target`, `hb_effect_run_gated`, `console_write_effect` or `hb_hal_radio_acquire`) or declared refused by a register row. An acoustic effect with no capture to open has no site, and listing it as refused would be a claim that the product refuses a capability it has decided to have. So it lands in the commit that opens the microphone, naming the act the record will carry - not before, and not as `RADIO_RX`.

**Partial work, and where it lives:** the detector's arithmetic was written and proved on 2027-01-02 - the spectrum's median as the reference, a peak that clears its neighbours and the median by a stated margin, the peaks written strongest first, a carrier tracked across windows within a couple of bins, and the on/off pattern that separates a modulated carrier from a steady one - with a suite of 16 checks at 0 failed. It is not in the repository, for the same reason A10's burst core is not: `check_callers` refuses public functions with no shipping caller, and the caller is the page this row waits for. It is held as a patch outside the tree. Its own defect while it was being proved: the first peak test only required a bin to lead its neighbours, so the top bin of a rising slope was a carrier; the test now requires the bin to stand clear of its lowest neighbour by the margin, and the slope case is in the suite.

*What it closes on:* a microphone field in the board profile, a receive-only capture path that hands over a bounded window, an FFT, a measured capsule response on a real board, `HB_EFFECT_ACOUSTIC_RX` naming the capture at the moment it is opened, and a frame of the band drawn from that capture beside the empty one.
