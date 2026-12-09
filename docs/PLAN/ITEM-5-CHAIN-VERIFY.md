# Verifying the chain where it is written

## The defect as the queue states it

The chain is written for every record and checked only when someone types the console command.
`hb_evidence_verify()` (`hb_evidence.c:836`) has one caller, in `hb_console.c`, and nothing verifies the chain on the
write path or when a case is opened. A chain nobody checks is a claim, not a control.

## What the code says, measured at 542a276

- `hb_evidence_verify()` is 280 lines and re-hashes every artifact in the case, re-links every metadata record in
  index order and compares the result with the saved head. Its cost is the whole case, every time.
- The write path (`hb_evidence.c:735-800`) raises the hardware count, appends the record to the in-RAM chain, saves
  the chain file, then appends the index line. Each of those three results is checked and a failure refuses the
  record. What it never does is read the chain file back and compare it with what it believes it wrote.
- The chain file is `{"count":N,"head":"..."}` - about 80 bytes - and it is the only thing on the card that says how
  long the chain is.

So the question is not whether to verify, it is what can be verified at what cost.

## The options, and what each costs

- **A. Full verify after every write.** Refused. It is O(n) per record, so a case with n records costs O(n²) re-hashes
  of the card. On a slow card that is minutes for a case that should take seconds, and it wears the card for a check
  that the next write repeats.
- **B. Verify the tail on every write.** After `chain_save()`, read the chain file back and compare `count` and `head`
  with the in-RAM values. O(1), two numbers, one small read. It catches a save that did not land, a card that
  answered success and did not write, and a chain file edited behind the device while it was running - which is
  exactly the class the write path is silent about today.
- **C. Full verify when a case is opened.** Once per case, bounded by that case's own record count, at the one moment
  a person has asked the device to work on that case. It catches a case tampered with while the device was off.
  `hb_evidence_case_begin()` is the site.
- **D. A full verify every N writes or at boot.** Deferred. It is a policy with a number in it (N) and the two above
  close the two windows the queue names. If it is wanted later it belongs beside B, not instead of it.

**Chosen: B and C.** B makes the write path check what it just claimed; C makes opening a case an act that cannot
succeed on a broken chain. A stays refused with its cost written down, and D is left for a decision rather than
slipped in.

## How it is proved

- **B, red first:** a host suite (the chain suites already link `hb_evidence` - `test_chain_legacy.c`,
  `test_chain_short_head.c`) drives a write, then corrupts the chain file on the stub card, then writes again and
  requires the refusal with its reason. Today that second write returns OK, and the suite's failure is the red
  direction.
- **C, red first:** a suite opens a case whose chain file and index disagree and requires `hb_evidence_case_begin()`
  to refuse and name what it found. Today it opens and the disagreement is discovered only by the console command.
- Both suites then pass, and the sweep is untouched because no frame changes.

## What this does not do

- It does not verify artifacts on the write path (that is A's cost), so a record whose artifact rotted after it was
  written is still found only by the console command or by C.
- It does not make the index line and the chain agree about a record whose index line failed to land: that case is
  already refused by the writer and reported as a short index by the verifier.
- It does not touch `case.json`, which is still not chained - that is the audit's finding, not this item's.

## Critical review of that plan

**The cost is affordable.** B adds one open and one read of an 80-byte file per record, on a path that already opens
and writes the chain file and appends an index line. It is the same order as the work beside it, not a second pass
over the case.

**The exclusion is already there.** `hb_evidence.c:527` creates the write mutex and `evidence_done()` releases it, so
the read-back cannot race another writer and the in-RAM chain cannot move under it. On the host the mutex is a stub
and the in-flight counter is what the concurrency suite measures; B must not depend on the mutex being real, only on
there being one writer, which is true on both.

**The first record is the edge.** `chain_load()` starts the count at zero, so B must compare against what
`chain_save()` has just written, not against a value read before the write. Comparing after the save is also what
makes B catch a save that did not land.

**No new result code.** A chain file that does not agree with the record just written is the same class as the
existing `HB_ERR_UNRECORDED` - the record is not recorded - and a new code would ripple through every name mapping,
the console and the pages for a distinction the log line already carries. The log line names the two numbers that
disagreed.

**C needs a decision that is not mine.** Refusing to open a case whose chain is broken is what the queue's rule says
("something on the device has to refuse when the chain is wrong"), and it has a cost the rule does not mention: the
operator is then locked out of the evidence on their own device, including the export that would let someone else
look at it. Two readings, and they differ in what a person can do at the worst moment:

1. **Refuse the open.** The case cannot be worked on until it is explained. Nothing can be added to a case the device
   cannot vouch for.
2. **Open it read-only, with the refusal on the page.** The chain is not trusted, so nothing may be written into the
   case, but the evidence can be read, exported and taken to someone who can explain it.

My recommendation is the second: it refuses exactly what the rule is about - accepting a broken chain as if it were
sound - without taking the evidence away from the person who needs it. That is a product decision and it is the one
thing in this item that should not be settled by me.

**What B and C still do not catch.** An artifact that rots after its record was written (that is A's cost, refused
above), and a chain file edited while the device was off and opened again through B's window only at the next write
(C catches it at case open, which is the moment it matters).

## B landed: the write path reads the state back

`chain_agrees_with_card()` in `hb_evidence.c` reads the state file before the record joins the chain and compares the
count and the head with the in-RAM chain. A file that is absent is not a disagreement (a case with no records has no
state), and a state that will not parse is `chain_load()`'s verdict to give rather than this function's. Only a state
that parses and says something else counts, and then the write refuses with `HB_ERR_UNRECORDED` and the log line
names both numbers: card N/head, device N/head.

Red first: `host/tests/test_chain_readback.c` writes a record, replaces the state file with a count of 7 and a head
from nowhere, then writes again and requires the refusal, the `HB_ERR_UNRECORDED` code, and the edited file still on
the card. Against the tree before this change it failed all three assertions - the second write returned OK and the
save overwrote the edited file, which is the defect in one line. With the change it passes 6 of 6, and the suites are
51 of 51.

C is next: the read-only case state, with the four conditions the decision set - no writes of any kind to that case
enforced where the writes happen, export still working and especially then, the refusal on every surface that
touches the case, and the state entered mid-case when a write fails rather than only at open. The wording is part of
it: the chain does not agree with itself and the case is open read-only, not that the evidence is invalid.

## C's map, measured at 2a104d5

**The write entry points.** Five places write into a case: `hb_app.c:163` (`authorisation.log`), `hb_gate.c:160`
(`authz`), `hb_trust.c:209` (the trust store), `hb_effect.c:111` (the effect record) and `app_mission.c:334` (a note).
All five funnel through `hb_evidence_write()`, which is where "no writes to that case at all" has to be enforced - a
check in each caller would be five labels and no state.

**The open has no opener.** `hb_evidence_init()` and `hb_evidence_case_begin()` have no caller anywhere in the
firmware: the only callers in the tree are `host/render/stubs.c` and the suites. `qareen_start()` in `qareen.c:50`
runs `hb_hal_init`, `hb_sys_init`, `hb_trust_init`, `hb_log_init`, `hb_config_init`, `hb_event_init`, `hb_perm_init`,
`hb_scope_init`, `hb_lock_init`, `hb_display_init`, `hb_netmgr_init` and `hb_ui_init`, and not the evidence module. So
the chain is never loaded at boot and no case is ever begun on the device, which means "verify when a case is opened"
has no open to hook today. That is a finding for the audit rather than something to fix inside this item: an entry
point that does not exist cannot be made to verify.

**There is no export to keep working.** Nothing writes `/storage/exports`; the only path off the device is the transfer
endpoint in `hb_web.c` (`:143`, `:169`, `:218`, each behind `hb_netmgr_xfer_enabled()`). So the second condition -
export still works, and especially then - is about that path: a read-only case must still serve its files, and the
test for it is that a file can be fetched from a case the device has refused to write.

**What this changes in the plan.** C's four conditions stand, and two of them now have a measured shape rather than a
site: enforcement lives in `hb_evidence_write()` and in whatever opens a case once something does; and "export"
means the transfer endpoint, not a bundle.

## The entry point: what it has to do, and the one thing in it that is a decision

**The boot init.** `hb_evidence_init()` belongs in `qareen_start()`'s list, after `hb_config_init()` (it reads the open
case out of the config) and after `hb_hal_init()` (it needs the card). Its own comment says it reloads the case from
the store at every boot, so the init is what makes "the case this device is working on" survive a restart. Its result
has to be handled the way `cfg` and `disp` are - a failed init is a sentence on the glass, not a silent default.

**The guard.** `hb_evidence_write()` refuses when no case is open, checked before the write lock is taken, with the
filename and mount checks, because a refusal must not hold anything.

The plan here said `HB_ERR_STATE` and no new code. That was wrong on one point and it was measured rather than argued:
`HB_ERR_STATE`'s sentence is "wrong state", which does not contain the word case, and the whole point of the step is
that the operator's sentence names the missing case. Reusing it would have satisfied the code and lost the sentence.
So the refusal is `HB_ERR_NOCASE` (-51), added to the enum and to `hb_result_name()`, and its sentence reads "no case
is open, so there is nothing to file this under". The `result-codes` gate, which fails a code with no name, is the
reason the two move together.

**The static default has to go with it.** `static char s_case[24] = "CASE-0001"` is why the current behaviour looks
harmless: with no case open, a write targets a case named after a constant from before cases had ids. The guard makes
the default unreachable, and the default should still go, because a value that is only unreachable because another
line refuses is a value waiting for that line to move.

**The decision inside this.** With the init wired and the guard in place, a device that has never had a case opened
cannot write a record at all. That is either exactly right - evidence belongs to a case, and a case is a deliberate
act - or it is a device that refuses to do its job until someone finds the right screen. The two readings differ in
what happens at first boot on a fresh unit:

1. **Refuse until a case is opened.** Every record before that is refused with its sentence. The operator must open a
   case, which is a real act with a real name attached to the evidence.
2. **Open a case automatically at boot when none is open.** Nothing is ever refused for want of a case, and the case
   ids become a record of sessions rather than of engagements.

My reading is the first, because the case is the unit the evidence is filed under and an automatic one would name
engagements nobody named - but it is a product decision and it changes what a fresh device does on its first press.

## Settled: why the write failed, and what "no case" has to become

Two readings of the same code disagreed and both were half right, which is worth keeping because it is the shape of
the defect.

- `s_case[24]` is initialised to `"CASE-0001"` at `hb_evidence.c:62`, the old shared constant, with a
  `HB_CASE_OLD_CONSTANT` define at `:67` and `s_case_name[40] = "unassigned"` at `:68`. So the module already has a
  concept of unassigned; it just does not apply it to `s_case`. "No case begun" and "the previous build's constant"
  are the same value, and that is exactly what makes a guard unwritable today.
- `s_unit` is empty until init, but `unit_id()` substitutes `"QR-UNASSIGNED"`, so no record is ever unit-less. That
  half is handled, and it is the pattern the case should copy.
- The `-1` is mechanical rather than a refusal: `cases/<case>/` is created by `case_begin` at `:418-419`, and the
  write's own `mkdir` at `:683-684` only creates the captures subdirectory under it, so with no `case_begin` that
  `mkdir` gets `ENOENT` and the `fopen` fails. Nothing noticed the missing case; a directory happened not to exist.
  The module is guarded by a side effect of a call that never happens.

**The order that follows, final:**

1. `s_case` starts empty, so "no case" is a state the module can be in, the way `s_unit` already has one. The old
   constant and the unassigned handling stay exactly as they are - they exist for a reason and they are not the
   defect.
2. The named refusal: a write with no case returns a code that says so, and the operator's sentence names the missing
   case rather than "failed".
3. `hb_evidence_init()` and the case open wired into `qareen_start()`'s list, like the other twelve.
4. B stays as it landed.
5. The read-only state on a real open.

The red-first test for step 2 is a write before any case open, asserting the named code and the sentence; against the
head it fails because the code today is the `ENOENT` one, not because nothing happens.

## Steps 1 to 3 landed at 692a55a

`s_case` starts empty. `HB_CASE_OLD_CONSTANT` and the unassigned handling are untouched, as the order said. The guard
sits with the argument and mount checks, before the lock, and returns `HB_ERR_NOCASE`. `qareen_start()` calls
`hb_evidence_init()` after `hb_config_init()` (the case identity) and after `boot_sequence()` (the card), and handles
its result the way the settings store's is handled: a boot fault note naming the chain head and the open case, a
headline, and a log line.

`host/tests/test_evidence_nocase.c` is red against `89e0e5c` on 2 of its 6 assertions - the refusal was not the named
code, and a case name was invented - and green here on 6 of 6. It also asserts the same write lands once init has run,
so the refusal is shown to be about the case rather than about the card.

**The first-boot question this settles.** `hb_evidence_init()` already generates a case named "unassigned" when the
store holds none, because no press calls `case_begin` in any build. Wiring it means a booted device always has a case,
so the named refusal bites only in the window before init, or if generation fails. That is neither of the two readings
above: the auto-open was already inside init and was only missing a caller. The case ids will therefore record sessions
until something opens a case deliberately, which is a register row rather than a defect in this item.

**One gate finding, fixed in the next commit.** `host/tests/push.sh` carried the repository URL and the repository name
is a protected name, so `check_protected` had been red since the script landed - 4962 files scanned, one hit, in the
helper itself. The URL now comes from `git config qareen.pushurl`, which is in `.git/config` and not in the tree.

What is left in this item is step 5, the read-only state on a real open, with the four conditions the decision set.

# Step 5: the read-only case state

The decision is settled (read-only, with four conditions). This is the plan for it, measured at `136aa88`. Nothing
here is implemented yet.

## The state

One pair of statics in `hb_evidence.c`, beside `s_case`:

    static bool s_case_ro;
    static char s_ro_why[96];

`s_ro_why` carries the sentence's cause, not the sentence, so the wording lives in one place. `hb_evidence_init()`
clears both before it loads the case, so a restart does not inherit a refusal from a case that is no longer open.
`hb_evidence_case_begin()` and `hb_evidence_case_new()` refuse while it is set - "no writes of any kind to that case"
is about the case, and a new case is a write to the store and to the card.

## How it is entered, in two places

**At open.** `hb_evidence_init()` loads the case, then runs `hb_evidence_verify(why, sizeof why)` - the function the
console's verify command already calls at `hb_console.c:217`. If it returns one of the disagreement codes
(`CHAIN_BROKEN`, `CHAIN_ORDER`, `CHAIN_UNREADABLE`, `CHAIN_ROLLBACK`, `CHAIN_UNLISTED`, `CHAIN_UNSIGNED`,
`CHAIN_LEGACY`, `CHAIN_NOCOUNT`, `CHAIN_UNCHECKED`), the case opens read-only and `why` is kept. `HB_ERR_NO_RECORDS` is
not a disagreement: an empty case is a new case, and locking a new case out of its first record is the defect in
reverse.

**Mid-case, on a failed write.** When `chain_agrees_with_card()` refuses a write with `HB_ERR_UNRECORDED`, the state
is entered there, in the same branch that produces the refusal, and the reason kept. That is condition four: the state
is not only a property of the open. A device that has been running for hours and whose chain file changed underneath it
must stop accepting records at the write that noticed, not at the next boot.

## Where it is enforced

In `hb_evidence_write()`, with the other refusals, before the write lock: if `s_case_ro`, return `HB_ERR_READONLY`
(-52) and log the case and the cause. All five writers (`hb_app.c:163`, `hb_gate.c:160`, `hb_trust.c:209`,
`hb_effect.c:111`, `app_mission.c:334`) funnel through it, so there is one check and no caller to forget.

The sentence, in `hb_result_name()`: "the case is open read-only: the chain does not agree with itself, so nothing can
be filed under it". It says the chain does not agree with itself and that the case is open read-only. It does not say
the evidence is invalid, because the device has not established that.

## The other three conditions

- **Export still works, and especially then.** The transfer endpoint (`hb_web.c:117`) builds its path from
  `hb_evidence_case()` and reads through the filesystem, not through `hb_evidence_write()`, so it is untouched by this
  state by construction. The test is not that it compiles: it is that a file already in a read-only case can still be
  fetched. The console's `verify` command must also still run, since it is the only way to read the chain on the device.
- **Refusal on every surface.** The case name is shown in four places: the mission page's Case row
  (`app_mission.c:242`), the console's case lines (`hb_console.c:233`, `:240`, `:364`), the gate's evidence check
  (`hb_gate.c:111`) and the transfer path (`hb_web.c:117`). One accessor serves them all:

      bool hb_evidence_case_readonly(char *why, size_t wn);

  The mission row reads `Case  <id>  read-only` and the console prints the same on the line it already prints. The
  transfer path does not refuse - it serves the file, which is the condition above.

- **The wording is part of the state.** No surface says the evidence is invalid, and no surface says "failed" without
  naming the case state.

## The red-first tests

1. `test_case_readonly.c`, at open: build a case with two records, edit the chain state file so it disagrees, call
   `hb_evidence_init()`, and require (a) the accessor reports read-only with a non-empty why, (b) a write is refused
   with `HB_ERR_READONLY`, (c) the record that was already there can still be read off the card. Against `136aa88` all
   three fail: the state does not exist, so the write returns `HB_OK` and the case keeps accepting records.
2. `test_case_readonly_midcase.c`: a write whose chain read-back fails, then a second write. The second must be refused
   as read-only, not as `HB_ERR_UNRECORDED` - the difference is that the first only says this write did not land and
   the second says the case has stopped accepting. Against `136aa88` the second returns `HB_ERR_UNRECORDED`, so the
   test is red for the reason the condition exists.

## Two debts this item does not pay, written here so they are not discovered later

- **A press that begins a real case.** `hb_evidence_init()` auto-generates a case named "unassigned" because nothing
  in any build calls `hb_evidence_case_begin()`. Every record on every device is therefore filed under one name. The
  workstream owes the operator a way to say which case this is, and it belongs in the queue as its own numbered item
  rather than as an implication of this one. It is not added here because the queue's header counts are derived from
  its item lines and `check_queue.py` fails the build when they drift; adding a row means regenerating that header,
  which is the audit's numbering to move, not mine.
- **"unassigned" has to be visible as a state, not as a name.** On the mission page and in the console it must read as
  no case has been opened, so what is recorded here is not yet filed under one - not as a case that happens to be
  called unassigned. That belongs with the row above: both are about the operator knowing which case the evidence is
  under.

# Critical review of that plan, before any of it is written

Read against the code at `f42e4be`. Four things in the plan above are wrong or under-specified. The first two change
what gets built; the last two are notes the implementer needs.

**1. Do not call `hb_evidence_verify()` at boot.** It recomputes the chain record by record, re-hashes every artifact
and checks the index against the card. On a case with a few thousand artifacts that is a full read of the card at every
boot, on a device whose boot is already the thing users complain about - and it answers a stronger question than the
state needs. The state needs one answer: does the chain state on the card agree with the chain the device just loaded?
That is `chain_agrees_with_card()`'s question, which step B already built, and at open it costs two reads of one small
file. So the entry at open is the read-back, not the full verify. The full verify stays where it is: on demand, in the
console. If the read-back agrees, the case opens writable, and a deeper disagreement still surfaces at the first write
that touches it.

**2. Refusing `hb_evidence_case_begin()` while read-only is the lockout the decision refused.** The plan said "a new
case is a write, so it is refused". That reads the condition too widely: the condition is that nothing may be filed
*into* a case the device cannot vouch for. Beginning a different case writes a new directory and a new store value; it
adds nothing to the refused case. Refusing it would leave the operator with a device that will not record anything
until the chain is explained, which is exactly the outcome the read-only decision was chosen to avoid. So: the write
path into the case refuses, `case_begin` does not, and switching cases is the documented way out. The one thing
`case_begin` must do is clear the state along with the case, so the new case starts writable.

**3. `HB_ERR_UNRECORDED` is not the same as "the read-back disagreed".** The state may only be entered from the branch
where `chain_agrees_with_card()` returned false. Other failures on the way to recording an authorisation are not a
disagreement and must not lock the case - a full card and an edited chain state produce the same code today and mean
opposite things about the evidence. The implementer has to split the branch, not add a line after the call.

**4. What the plan deliberately does not do.** A card removed mid-run and reinserted with a different chain is not
noticed until the next write or the next boot. That is acceptable and it is not an oversight: there is no card-removal
event to hook, and the write that notices refuses. It belongs in the register as a limit rather than being papered
over with a poll.

With 1 and 2 applied, the shape is: `chain_agrees_with_card()` at open, the same check mid-case, `HB_ERR_READONLY`
enforced in `hb_evidence_write()` only, `case_begin` still allowed and it clears the state, and one accessor for the
four surfaces.

# The rule both states point at: position depends on value

A state that says the case is not healthy is not an identity row. It goes at the top of the page, above everything
else, so it is there without scrolling on every panel - because a refusal that has to be found is not a refusal. A
healthy case carries nothing extra: the identity block is where the case's own row belongs, and a row that is always
there is a row a reader learns to skip.

This is condition 3 of the read-only decision and it is also what item 33's "no case has been opened" has to do. It is
written once, here, and the code points at this paragraph rather than repeating it.

Measured at `1689b03` on all five boards by `check_rostate.py`, one frame each way per board: the read-only row is
visible at y 38..53 on the cardputer, 116..131 on the t-deck and 160..175 on the three 480x320 boards, and absent when
the case is healthy.

# Item 33: the press that begins a real case

Decided at 2246371, after one correction that is worth keeping in the plan because it was a wrong assumption of his and a right one of mine:

**The console is the interface.** On a cyberdeck the person who begins a case is at a prompt, so `case begin [name]` is the surface item 33 builds. The action button moves to its own queue row: the first `lv_button_create` in the tree is a UI framework decision, not a corner of a case-lifecycle item, and it deserves a row that says so.

What survives from the earlier ruling: **beginning a case generates the id; it never takes one from a person.** `case begin [name]` generates and starts. A separate form selects or attaches to an existing case by id. An id typed at a prompt to start something new is how two cases end up sharing an id, or one case carries a typo, and both are discovered at the worst moment. The name is optional and short: a name is for a human reading a list later, and a case with no name is not broken.

## What is measured at 2246371

- The console is a `strcmp` chain that already carries `verify`, `head`, `claims`, `radio`, `time`, `unlock`, `scope` and `detect reset`, so the command is a few lines in that chain and the harness reaches it the way it reaches the others.
- `hb_evidence_case_begin()` has no firmware caller anywhere, which is where this item started.
- `hb_evidence_case_new()` builds `C-<date>-<nnn>` and falls back to `C-U-<nnn>` when the clock is undisciplined, so the RTC half of the id constraint is half met. **Not yet established, and the first measurement of the implementation: where the counter comes from, and whether it survives a reboot with the card in and the clock unset.** That decides whether the id needs a card-backed counter or the existing one is enough.
- Nothing in the firmware draws a button (`lv_button_create` in no file under `components/`), which is why the button is now item 34 and not a corner of this one.

## The conditions, each with a test that fails without it

1. **The command begins a case.** A console transcript shows `case begin <name>` and the case that results; a suite calls the same entry point and asserts the case exists with an id that is not the old shared constant.
2. **The id is generated, and unique across reboots.** Two begins in a row give two distinct ids; a begin after an `hb_evidence_init()` that reloads the store gives a third distinct id. This is the test that fails today, because nothing begins a case at all.
3. **The id does not depend on the clock.** With the date undisciplined the id is `C-U-<nnn>` and still unique across two begins. The suite unsets the clock and requires two distinct ids.
4. **The name is optional and lands in the record.** A begin with a name puts that name in `case.json` and in the store; a begin with no name is a success and the case is not broken.
5. **"No case has been opened" reads as a state, not as a name**, on the console and on the mission page, and inherits the position rule above so the sentence is at the top of the page.

## What this does not do

It does not remove the "unassigned" generation inside `hb_evidence_init()`. That stays as the stopgap it is until the command is proved; removing it in the same change would leave a device that boots into "no case" with no way out if the command is wrong. The removal is its own commit afterwards, and it is the commit that makes condition 5 the normal first-boot state.

## Item 33 landed at 58e1061 and 1aec5c1

`case begin [name]` begins a case and `case attach <id> [name]` selects one that exists, both through `console_write`,
so they need the PIN when one is set and their effect is recorded. The id is namespace then counter: the namespace
fixed-width and zeros today, the counter from `case_seq_next()`, which is NVS-backed and only ever goes up. The date is
out of the id entirely.

The stopgap is gone: `hb_evidence_init()` no longer generates a case named "unassigned", so a device that has never
been told which case this is stays in "no case", refuses writes with `HB_ERR_NOCASE`, and says so on both surfaces -
the mission page's top note and the console's `case` line, with the line that leaves the state next to it.

Proved both ways, per condition:

1. The command begins a case and the id is generated, not typed: `test_case_begin.c`, 11 of 11, red on 3 of them
   against the previous source.
2. Unique across a reboot: two presses give two ids, and a press after an `hb_evidence_init()` that reloads the store
   gives a third.
3. Independent of the clock: the suite runs with the date undisciplined and the ids are still namespace then counter
   and still distinct.
4. The name is optional and reaches the package: asserted against `case.json`, and a press with no name still begins a
   case.
5. The no-case state reads as a state: `test_evidence_nocase.c` (init invents nothing, the write is refused by name,
   the same write lands once a case is open) and `check_rostate.py` per board - the sentence visible at the top on all
   five, absent when the case is healthy.

What this does not do: the mission page still has no button. That is item 34, and it now has a command to call rather
than a lifecycle to invent.
