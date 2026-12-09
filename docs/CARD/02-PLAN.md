# The card - plan

Follows `01-STUDY.md`. Six requirements, five open questions. This answers them and names the files, the checks
and the order. No screen and no UI copy: the surfaces this plan adds are console commands and one Terminal command
whose output is data, because the redesign sheet owns the pages.

## The answers

**1. Where the marker lives (and what a second device does).** One file at the volume root, `QAREEN.ID`, 8.3-legal
so a camera or a laptop shows it as a file rather than a name it cannot draw. Its plaintext body is fixed-order
ASCII: the format version, a random 16-byte card id in hex, the total the mount reported, and the two budgets. Then
one more line: `sealed=`, holding `hb_seal()` of the card id and the budgets under the device key, hex encoded.

Three states fall out of that, and they are the three a person can meet:

| on insert | marker | unseal | the device does |
|---|---|---|---|
| a stranger's card | absent | - | reads it and shows a summary; erases only behind a yes |
| this device's card | present | opens, id matches | mounts, says nothing, asks nothing |
| another Qareen device's card | present | does not open | says the data half is sealed to the device that made it, and offers no way in |

A marker that is present and carries no `sealed=` line, or a seal that does not open, is refused by name: that is
D137's plaintext refusal meeting a real filesystem for the first time, and it is the case a stranger's card most
often meets. It is a sentence and a refusal, not a crash.

**2. What "half the card" means.** Two budgets, computed once at initialisation from the total the mount reported,
stored in the marker, and checked at every write. Half of the *free* space moves under the check and could not be
verified twice; half of the total is a number a person can hold and a test can pin. One check, in one function,
called by the one write path - not a partition table, so the card stays a plain FAT32 volume everywhere else.

**3. What the first-insert flow shows.** A bounded walk: at most 256 entries, two levels deep, and the summary is
the entry count, the KiB in use and the largest entry by name and size. When the cap stops the walk the summary
says so, in the same breath, rather than implying the card was counted whole. A 64 GB card of photos cannot be
allowed to hold a page for a minute.

**4. Refused library entries.** D135 already decides this and the plan does not get a second opinion: capability
filtering hides and counts, a refusal somebody asked for is recorded with its code and the id it refused. So the
card's library half carries an index of the tools this board can run and the count of what it hid; it does not
carry a second refusal log. A refused entry is shown from the record the refusal already wrote.

**5. The 64 GB cap.** A cap on initialisation, not on mounting. A card larger than the cap is refused when the
device is asked to set it up, with a sentence that names the cap; a card this device already marked keeps working
whatever its size, because the cap is a promise about what the device will make, and a card that worked yesterday
must not stop because a rule arrived today.

**The sealed half (recorded as D138).** The data half is sealed, the library half is plaintext, for the reason the
study gives: a library a laptop cannot fill is not a library. The cost is stated in D138 in the same words the
limit is stated everywhere - this protects the data if the card is lost or stolen, not the device - and the
library's names are the least informative set that still lets a person find a file.

## Files

| file | what it holds |
|---|---|
| `components/qareen/src/core/hb_card.h` | the states, the marker struct, the budget check, the scan summary, the sentences |
| `components/qareen/src/core/hb_card.c` | marker parse and write, inspect, init with read-back, the bounded walk, the budget check |
| `components/qareen/src/core/hb_console.c` | `card`, `card init`, `card erase` - the device's own shell, no copy, no screen |
| `components/qareen/src/apps/app_terminal.c` | one `card` command that prints the summary the console prints |
| `components/qareen/interfaces/hb_hal_host.c` | `HB_STORAGE_TOTAL_KB` so a host test can be a 32 GB card or a 128 GB one |
| `host/tests/test_card.c` | the suite: every state, both budget edges, the cap, the walk's cap, the read-back |

The card module uses `fopen` on `hb_hal_storage_root()`, which is how every other file in this tree reaches the
volume (hb_log, hb_evidence, hb_trust, hb_scope), and which the host HAL already points at a directory of the
caller's choosing. That is what makes a real suite possible: the tests run against a real directory on a real
filesystem, not a stub of one.

## Order, one commit each, red first

1. `hb_card` skeleton with the marker format and `hb_card_inspect` - states only, no init. Suite: a directory with
   no marker is FIRST, a marker sealed by this device is MINE, a marker whose seal does not open is refused by name,
   a marker with no `sealed=` line is refused as plaintext (D137). Red first: each case asserted against a
   function that does not yet exist, then against the version that always answers FIRST.
2. `hb_card_init` with the read-back: writes the directories, the marker and the library index, then re-reads the
   marker and re-decides. Suite: after init the state is MINE from a fresh inspect; with the write dropped
   (a plant that makes the marker write return failure) init fails rather than reporting success.
3. The budgets: `hb_card_allows(half, used_kb, add_kb)` with both edges, and the cap on initialisation with a card
   already marked above the cap still mounting.
4. The bounded walk and its summary, including the case where the cap stops it.
5. The console commands, then the Terminal command. Each behind the gate it belongs to: `card init` through
   `HB_EFFECT_CARD_WRITE`, `card erase` through `HB_EFFECT_ERASE`, and the erase refused without a `yes` on the
   same line.
6. The library index written in the same commit as the format (requirement 6's "lands with the format, not after
   it"): the tools this board can run, the hidden count, and nothing about the refusal log that D135 owns.
7. `DECISIONS.md` D138, and the counts regenerated.

## What this plan does not do

- No screen. The first-insert summary is printed, not drawn, until the sheet says which page owns it.
- No signed library install: D133's path needs a key the device already trusts, and provisioning is parked (Q405).
- No claim that any of it has run on a board. Every check below is a host check against a real directory, and the
  commit that lands each one says so in those words.
