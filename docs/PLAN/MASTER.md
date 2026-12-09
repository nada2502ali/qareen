# The master plan: four documents, one device, one order

**Which question this answers:** the product's roadmap, bring-up to release; what to do next is `docs/PLAN/QUEUE.md`, and `docs/PLAN/QUEUE-FOUR-PHASES.md` is the ordering this replaced.

Four files describe this device in four vocabularies and none of them knows what the others say. `docs/PLAN/QUEUE.md` orders the work. The register says what is wrong with the code. The gap table says where the device stands against the market. The bracket plan proposes an order for the gap work. This file puts them side by side: where they name the same work, where they disagree about the same row, and what order the whole thing goes in.

It changes none of the four. The queue keeps its order and its numbers. No bracket item becomes a queue item. No row number here is invented: every one is copied from the file that owns it, and every figure carries the commit it was counted at.

## 1. What each file is, and the tree it was counted at

| file | what it counts | the commit it was counted at | the count it carries |
| --- | --- | --- | --- |
| `docs/PLAN/QUEUE.md` | planned work, in dependency order | header counted at `f05cd2f`; the copy read here is the tree at `a7e2313` | 60 items: 16 closed, 2 partly done, 42 open. The header is derived from each item's `State:` line and a check fails the build when it drifts |
| the register (`docs/AUDIT`) | defects | each row carries its own measurement commit, from `a351453` to `a7e2313`; the file's count line says `measured at unknown` | 215 rows: 159 open, 56 closed, 3 of the closed folded into another row. Proof: 21 rule, 18 frame, 176 read, 0 none |
| the gap table | capability and layer position against the market | `022d0ac` | 21 rows: 15 capability, 6 layer |
| the bracket plan | a proposed order for the gap work, explicitly not a queue | `022d0ac`, against HEAD `598ea42` | 18 items in four levels |

No two of these describe the same tree, and the queue says so about itself: its header is stamped `f05cd2f` while the copy read here is `a7e2313`, so an item closed between those commits does not show in the header. The register's rows reach `a7e2313` and start at `a351453`. The gap table and the bracket plan are statements about `022d0ac`.

Two headers, and only one of them is held to anything. The queue's count is generated from the item lines and a check fails the build when it drifts. The register's count line is typed and says `measured at unknown`, which is the shape of register row Q454: a sentence that states a number and nothing that fails when the number moves.

## 2. The three totals, each with its source and its commit

**How much of the queue is done.** 16 of 60 items closed, 2 partly done, 42 open, counted from the `State:` line on each item at `f05cd2f`. Read in the `a7e2313` copy. The two partly done are the third state the header keeps separate, and a partly done item is not a closed one.

**How much of the register is proven by something that can fail.** 39 of 215 rows: 21 held by a rule, where a named check goes red when the behaviour breaks and was watched going red, and 18 held by a frame that shows the behaviour and carries the fact. The other 176 are held by reading: only the source shows it, nothing goes red when it breaks, and a reader has to re-read the source to know whether it is still true. Split by state: the 56 closed rows carry 37 of the 39 (arithmetic from the two tallies, not a fourth count), and of the 159 rows still open, 2 carry a rule, none carries a frame, and 157 are held by reading.

**How much of the gap table has work against it.** 13 of 21 rows, at `022d0ac`: 8 have a queue item, 5 have only a register row, 6 have nothing in either file, 1 is a refusal rather than a gap, and 1 needs no work. Section 5 is the row-by-row table.

One cross-check, from the gap table's own sources at `022d0ac`: `docs/CLAIMS.md` carries 30 claims, 0 proven, 21 unproven, 9 refused, and no claim carries evidence from hardware. The register's proof column and the claims table agree on the shape: most of what this project has is reading.

## 3. Where the queue and the register are the same work

- The queue's own defect-base table says the register was down to twelve open rows at `fef49e7` and that "everything else in the register is closed and evidenced". The register in hand holds 159 open rows, measured from `a351453` to `a7e2313`.
- 42 of the queue's 60 items name no register row at all.
- 15 open register rows are named inside queue items; 144 are named nowhere in the queue file. The one row that appears only in the queue's prose is a closed finding.
- The queue and the register are different ledgers and are not added together. The queue's header says this in its own words, and it gives the example: item 11b was Q357.

The same work by both numbers, every open register row the queue names:

| register row | verdict at `a7e2313` | queue item | the work both are about |
| --- | --- | --- | --- |
| a closed finding | defect, small | 7, 30 | a state-hidden item still records a change |
| Q279 | unknown | 27 | the log's durability, which only a card can settle |
| Q303 closed | defect, small | 30 | two surfaces answer "which apps are on this device" differently |
| Q350 | defect, small | 9a | the band lights the radio glyphs from state, never from the owner it names |
| Q351 | defect, small | 9b | a refused START is silent on the boards that ship first |
| Q352 | defect, medium | 9b | five app-level refusals say nothing on the glass |
| Q353 closed | defect, large | 9b, 11, 11b, 12a, 16a | a card write the gate never approved |
| Q354 | defect, large | 9b | a refusal the operator cannot see is a log entry, not a refusal |
| Q357 | defect, medium | 11b, 12b, 16a | an effect and its setter connected to nothing |
| Q384 closed | defect, small | 11e | `qareen_start` discards the config layer's result |
| Q393 | defect, small | 11q | the boot fault is recorded and never read |
| Q397 | defect, medium | 11f | a forgery count that is incremented and never shown |
| Q400 | defect, medium | 11d | a task that ended is indistinguishable from one that crashed |
| Q449 | defect, medium | 3 | the record's write path has no instrument on the host |
| Q450 closed | defect, medium | 8, 9 | 27 frames on five boards from one arithmetic |

Q353 closed is named by five queue items and Q357 by three. That is the one place the two ledgers are properly cross-referenced, and it is worth keeping the shape: a large register row is where several items land, not where one item hides.

## 4. Where the queue counts work the register has already settled

- Item 1 is closed at `5ae318e` and Q307 is closed at `d630462`; the queue keeps both rows in place rather than deleting them, which is the shape to keep.
- The three rows the queue's defect table calls "what is left" carry the register's own verdicts: a closed finding defect small against "narrowed, not closed", Q279 unknown against "open, hardware", Q303 closed defect small against "residual". The queue's state words are the better statement of a closed finding, because the register's `small` says how big the work is and the queue says how much of it is proved.
- The queue's defect paragraph says nine rows closed this morning and that two of the nine are still open in the register. The register shows one: a closed finding, defect small, a failed log open is silent while the page says "persist: on". The queue's "two" is a typed count of the same family as the register's own header, and it is one off.
- Q279 is the case that matters for the plan. The register's verdict is `unknown`: it cannot be decided from the tree and needs a measurement on a card. The queue gives it item 27, six measurements. Both are right and they are different claims: the register says the row cannot close from the tree, the queue says the measurement is work. Item 27 should say it is a measurement task so the two files read as one statement.
- The register's three `not a defect` rows and eighteen `unknown` rows are not queue items and should not become any. If a list here is to shrink, it is not the queue that shrinks.
- The queue carries items with no register row at all, which is the register's gap and not the queue's. A defect that is approved work and not a register row is invisible to every proof count in this file.

## 5. Where the gap table asks for work nothing else covers

Our state is the gap table's own three-word judgement at `022d0ac`. Work is the queue item and register row that exist today, by number.

| gap row | our state | work against it |
| --- | --- | --- |
| Wi-Fi scan | weak | register Q344; no queue item |
| Wi-Fi monitor | weak | register Q387; no queue item; bracket 13 |
| BLE scan | weak | nothing in either file |
| Sub-GHz RX | absent | queue 24 |
| Sub-GHz TX | refused (C13, D54) | a decision, not a gap |
| NFC | weak | nothing in either file |
| IR | absent | register Q452, Q464; no queue item; bracket 15 |
| nRF24 | absent | nothing in either file; bracket 16 |
| USB HID | absent | nothing in either file; bracket 17 |
| GPS | absent | nothing in either file; bracket 12 |
| storage and the card | weak | queue 25; register Q353 closed, Q320 closed |
| update path | absent | register Q403, Q412; no queue item; bracket 14 |
| UI and launcher | weak | queue 8, 9; register Q450 closed |
| time | weak | register Q389, a closed finding, Q362 closed; no queue item; bracket 8 |
| console | strong | queue 16; register Q359 |
| evidence chain | strong, and unique in the market | queue 5, 15; register Q308 closed |
| scope and gate | strong, and unique in the market | queue 11; register Q312 closed, Q353 closed |
| boot and self test | weak | queue 28, 29; no register row |
| on-hardware proof | absent | queue 29; no register row |
| reach, release, flasher | absent | nothing in either file; bracket 18 |
| docs that tell the truth | strong | needs no work; `check_register.py` is behind it |

Counted: 8 rows have a queue item, 5 have only a register row, 6 have nothing, 1 is a refusal, 1 needs no work. The six with nothing are BLE scan, NFC, nRF24, USB HID, GPS and reach. Naming them is the whole of this section. None of them is added to the queue by this file.

## 6. Where the bracket plan overlaps the queue, and where it is the only plan

Four of its 18 items are the implementation half of a queue item: bracket 7 is queue 16, bracket 9 is queue 8 and 9, bracket 10 is queue 5, bracket 11 is queue 29. The bracket plan says so itself, and giving both numbers is the right way to say it.

Fourteen have no queue item. Six are checks that exist in neither file: pin conflict in `boardgen.py`, `make boardcheck`, the memory floor, the verify-path leak, card alignment, and the per-board input backend, which is the one conditional on an audit result at `598ea42` because its evidence is `hb_display.c:100` at `022d0ac`. Six are whole features: GPS, packet monitor, the update path, IR, nRF24, USB HID. One is not code: reach. One is the same work as a gap row whose register half exists and whose queue half does not: time, bracket 8.

Nothing in this section moves a bracket item into the queue.

## 7. The four phases

Each phase is a dependency order over rows that already exist. It does not renumber the queue and it does not add an item to it. Each ends at one number that can be counted in one of the four files, at the commit named beside it.

**Phase 1. The record, and the small defects.** Improves what exists.
Queue items 3, 4, 5, 6 and 30, and the register's 77 small defects in the queue's order, each ending with a check or a frame that fails when the behaviour breaks.
Starts at: rows held by a rule or a frame, 39 of 215 at `a7e2313` (21 rule, 18 frame), of which 2 of the 159 open rows carry a rule and none a frame.
Ends at: 46 of 215. Seven rows, and each is tonight-sized for a stated reason: Q352 and Q321 closed, the two open rows that already carry a rule, so the work is the row and not the rule; Q312 closed, Q453 and the gate-target row, the three small defects whose verdict names a suite that already runs, so the failing direction is an edit to a suite rather than a new harness; and queue items 5 and 6, which the queue's own page gives as under a day each and which land with the check that closes them. The phase's ceiling is the 77 small defects. 46 is what one night holds, not what the phase is worth.

**Phase 2. The device, once.** Improves what exists, and needs him and a card.
Queue 13, 14, 15, 28 and 29. Bracket 11. Gap row: on-hardware proof.
Ends at: claims carrying evidence on hardware, 0 of 30 at `022d0ac` to 1. One claim, one board, one read-back. Every other number in this file is a claim about a tree until this one moves.

**Phase 3. What the market has and we do not, the cheap half.** Improves what exists.
Queue 8, 9 and 16. Register Q344, Q387, Q353 closed, Q320 closed, Q450 closed, Q457, Q359, Q389, a closed finding, Q362 closed.
Ends at: weak capability rows that are strong, 0 of 7 at `022d0ac` to 5 of 7. Wi-Fi scan, Wi-Fi monitor, storage, UI and time move; BLE scan and NFC stay weak, and NFC has no row in either file to move it.

**Phase 4. Two new features, and no third.** Adds.
The update path with rollback (register Q403, Q412 at `a7e2313`; bracket 14), because the two 6 MB slots and the `otadata` partition already exist for a path nothing walks, and until it lands every mistake is a reflash. GPS and wardriving (bracket 12), because it is the cheapest whole gap: a UART, a parser, and the scan recorded with its position.
Ends at: absent capability rows, 6 at `022d0ac` to 4.
Queue 24, the Sub-GHz receive path, is the third feature and is deliberately not in this plan. It stays where the queue put it and enters when one of these two lands. That is the ceiling: two new features here, with one already in the queue behind them.

## 8. What is not in the plan, and why

- Deauthentication, jamming, credential capture (C17, C18, C19) and Sub-GHz transmit (C13, D54). Absent, not deferred.
- IR. Absent from the device, and the register already says the claim cannot be probed on either board that lists it (Q452, Q464 at `a7e2313`). Uncovered, not added.
- nRF24 and USB HID. No register row, no queue item, nothing in the tree. Named uncovered. USB HID needs a register row and a gate before a line of code.
- Packet monitor. Register Q387 is its prerequisite, and Q387 is in phase 3.
- Reach, a release and a web flasher. Not code in the tree, and the gap table's own judgement at `022d0ac` is that it outranks a new feature. It needs an owner, not a phase.
- The register's 3 not-a-defect rows and 18 unknown rows.
- The bracket plan's items 1 to 6 and 13. Checks and features the queue does not carry; phase 3 covers the register rows that have a home, and these have none yet.

## 9. How this file stays true

1. Every figure carries the file it came from and the commit it was counted at. Where two files disagree, both numbers stay and each keeps its file. The queue's twelve open at `fef49e7` and the register's 159 open at `a7e2313` are both true statements about two files.
2. Nothing here is added to the queue, and no bracket item is moved into it. If a gap row is to become work it enters the queue as a new item by the queue's own rule, and this file is edited to say where it landed.
3. The phases are a dependency order over the queue's order, never a second order. When the queue changes the phases change with it and the counts are recomputed at the new commit.
4. A figure this file cannot compute from the four files says `unknown`. It does not estimate, and it does not average two sources into a number that no file carries.
