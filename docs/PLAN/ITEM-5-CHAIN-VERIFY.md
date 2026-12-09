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
