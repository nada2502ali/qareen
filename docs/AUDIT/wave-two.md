# Wave two: N1 to N8 and D27 to D35

Written at `cfefb59b`, at the end of the batch, for the next person before they touch this tree. It is the account of a
day's fixing, not a record of the tree's state; the state is `handover.md`, and the rows are the ledger beside this file.

## What was found

Twenty-one defects, in two lists that turned out to be the same list twice. Track A read behaviour and failure paths;
track B read claims, docs, build and boards. Each re-read the tree at a commit where the previous wave had closed, and
each found that the wave had closed the instances and left the classes.

The classes, in the order they cost time:

**A check that sets up the state it tests.** The bootstrap suite asserted that a fresh device is refused for the
capability and that the grant lands, and it could not reach the permission at all - because the gate asks for the scope
before it asks for the permission, and the scope module was stubbed out to make the refusal deterministic. The suite was
asserting the one thing it had disabled itself from testing. The same shape, one level out, in four seam checks: they
drove the decision helper one level below the caller, so a regression in the caller's own wiring passed every one.

**A check that certifies its subject with its subject.** `check_claim_prose` collected every `hb_` name that appeared
anywhere in the tree, including `hb_claims.h` - the file whose prose it was checking. A name written into a claim row
with parentheses existed, for the purpose of the check that reads the row. The auditor planted `hb_scope_revokes()`,
which exists nowhere, and the phantom `hb_scope_confirm()` that an earlier row was already about; both passed.

**A guard whose failure the guard cannot see.** `check_frames` compared how many frames were recorded with how many the
manifest names, so one scene missing and another drawn twice passed, and a basename recorded for one board was accepted
for any board. `check_board_docs` flagged a board only when the image cell began with "no", so a bolded `**no**` passed
while `no` failed - and the column bolds its other values. `check_gate_chain` printed how many gates it had read and
compared that to nothing.

**A number that lives in two places.** The register's fifth state landed in the gate and on the screen and did not land
in the arithmetic or the prose: a generated line said 32 claims with four buckets totalling 23, the README said 30 rows
one commit after the register had 32, and the file a reader opens to understand the register listed three decisions
against an enum of five.

**A test asserting its own assumption as the product's limit.** The fuzz harness trapped on `pairwise_count > 4 ||
akm_count > 8` - the fixture's numbers, written as if the parser's bounds - so a correct parse of a legal frame
killed the fuzzer and the gate went red naming a defect that was in the assertion. The same shape as the proof whose
`refused_by_register` counted only HB_DEC_REFUSED while the gate refuses HB_DEC_ABSENT as well: cbmc answered with a
counterexample on C13 and the counterexample was the model's. Four instruments in one day, all of them the same
mistake - the check carrying a copy of what it was checking, and the copy being narrower than the thing.

**An instrument whose output depends on something it does not control.** The Files scenes render from one fixed path
(`/tmp/hb-scene-storage`, emptied and refilled per scene, with `/tmp/hb-scene-utf8` beside it), so a frame's contents
depend on what else wrote that path in the same run - and on the runner they were not the frames the baseline held,
while on the machine the baseline was accepted from they were. The sweep is 520 of 520 byte-identical here and the
host job is red there, for a difference the tree does not contain. It is the eighth instrument defect of the day and
the only one still open: the fix is a fixture root that carries the board or the process, then a deliberate
re-acceptance of exactly the frames that move.

**And the fix that was approved for it would not have fixed it.** The eighth class was diagnosed as a shared /tmp path
and the approved fix was a fixture root that carried the board. Two directories with the same 25 names in opposite
creation orders rendered byte-identical frames, and the first row was `evidence-23.bin` both times - so the variable
was never the path, it was readdir order, which is the filesystem's and not the tree's. Changing the root would have
changed the path and left the order exactly as broken. The general lesson, and the reason this is written down: a
diagnosis is a hypothesis until a second measurement disagrees with the first, and the measurement that settles it is
usually one directory and one comparison, not a fix.

**A verdict read as a note.** The sixth class, and the only one that is about the person reading the gates rather than
the gate. `check_callers` printed two failure lines after a list of orphans, the reader took them for the gate's own
notes because that is where a note would sit, and reported green - twice, on two commits. The gate had said what it
meant both times; the reading was the defect. The same shape as "520 of 520" being `./sweep.sh` rather than the gate:
both readings were true and the sentence built on them was bigger than the reading.

**A green badge over a red tree.** The workflow ran the gates, and a red gate did fail it; the Pages deploy fired
independently and published anyway. Nobody ran the set locally either, which is why two gates - `check_callers` and
`check_stubs` - had been red on `main` for hours while every report said green.

## What the next person should read before touching this tree

1. **The gate asks before it decides, and the order is the product.** The register, then the image, then the authority,
   then the scope, then the token, then the capability bits. A refusal names which of those it is, and a test that stops
   at the first refusal has proved the first one and nothing behind it.
2. **An instrument that cannot fail is not an instrument.** Every check in this batch was watched going red on the code
   it names, then restored, then watched green - and the red direction has to drive the caller, not the helper below it.
   A suite that stubs the thing it proves is the same defect as a check that sets up the state it tests.
3. **A document that looks right is not evidence.** The only way to tell is a second source that disagrees. A comment's
   claim about the code, a page's claim about the register, a badge's claim about a job - each was wrong somewhere in
   this batch, and each was found by comparing it to the thing it described rather than by reading it.
4. **A gate's verdict is its exit status and its closing summary line, never the absence of a complaint.** A red
   gate's failure lines sit where a note would sit; a green run ends with the summary that says how many things it
   read. If that line is not there, the gate did not pass - it stopped somewhere above it. This one applies to the
   reader, not to the gate, which is why it is here and not in a commit message.
5. **A number that nothing reads rots, and a sentence that describes code it no longer has is a defect of the same
   kind.** Five comments cited documents that `.gitignore` keeps out of the repository; two of them had been unreachable
   for weeks and nothing said so, because the checker that exists for exactly that read two `.md` files and no source.

## What landed

| commit | what |
| --- | --- |
| `e3390024` | the bootstrap's middle step: a token the device verifies, the permission refusal behind it, and the AP starting |
| `ae5236e5` | the reserve's two facts (full and unmeasured are different answers), one press one number, a comment that argued for code it did not have, the register's summary missing a state |
| `1079b006` | the hop check drives `hop_channel`, not the decision below it |
| `b60ca7c2` | the NFC poll, the boot radio step and the gate count, each driven at the caller; four gates that had never been read |
| `e444b01c` | the GPIO drive pressed through the app with a minted token, the body's proof kept beside it |
| `52eff6ea` | the citations a reader cannot follow (eight of them, not five), and four sentences that outlived their code |
| `6857cd0c` | the fifth state in the arithmetic and in the prose |
| `f0e938d1` | four guards that could not fail, and a debt line for a row that never owed one |
| `411a56b9` | the README's register numbers held to the generated table, and the row for the frame whose path disagrees with its state |
| `cfefb59b` | the register's seal at that commit |

Every fix carries the case that goes red without it, in its commit message, with the number the run printed.
