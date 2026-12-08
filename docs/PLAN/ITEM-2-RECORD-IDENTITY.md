# Item 2: the record's identity - a unit id, and a case id unique per engagement

Queue item 2, band 1. Written before any code, in the order the process asks for: what the references say, what
the tree does today, what that means to the person holding a case, the plan, the review of the plan, the flaws it
found, and only then the implementation.

## 1. The item

> No record carries a unit id, and the case name and assessment id are effectively constant on every unit, so two
> units' case files cannot be told apart and a record cannot be attributed to the device that wrote it.
> *Why here:* it is the cheapest part of the trust gap and it makes every later record claim checkable. Late cost:
> every case file written before it is un-attributable, and the station's provisioning record has nothing to match
> a physical unit to.

## 2. What the tree does today, with lines

- **The case id is a constant on every unit that ships.** `s_case[24] = "CASE-0001"` (`hb_evidence.c:59`), and
  `hb_evidence_init()` reads NVS key `case` with `"CASE-0001"` as the default (`:286`). `hb_evidence_case_begin()`
  (`:292`) is the only function that sets it, and it has **no production caller at all** - the only callers in the
  tree are `host/tests/test_evidence.c`, `host/tests/test_evidence_lock.c` and the render stub. So the default is
  not a fallback, it is the shipping value.
- **The chain's high-water count is keyed by the case id.** `case_hw_key()` (`:112-121`) is FNV-1a over `s_case`,
  stored in NVS as `ev_hw_%08x`, and `chain_path()` (`:152`) is `<root>/chain/<case>.json`. The count exists so a
  deleted case directory is detectable (Q134, Q207).
- **A record carries no unit and no case.** The metadata JSON (`:552-566`) is
  `file, bytes, sha256, source, assessment, time_unix, time_source, monotonic_ms, anchor, rules, parser, fw`. The
  case is only the directory it sits in, and there is no unit field anywhere.
- **A device id exists, but it is short and it is not in any record.** `hb_hal_init()` builds
  `s_board.device_id = "QR-%02X%02X%02X"` from the **last three** MAC bytes (`hb_hal_board.c:70`), into a 20-byte
  field (`hb_hal.h:14`). 24 bits, chosen for an access-point SSID, and nothing writes it to the card.

## 3. What that means when two devices produce evidence with the same case id

This is the part a person actually experiences, so it is written out rather than implied.

1. **Two chains that look like one.** Both units write `<root>/cases/CASE-0001/`, and both write
   `<root>/chain/CASE-0001.json`. Two cards handed to one recipient, or one folder assembled from two cards, is a
   directory that cannot be told apart by name. Whichever `chain.json` is in the folder is the count for that
   folder, so a merged folder either fails verification (the other unit's records are "extra") or, if one chain
   file is dropped, silently verifies against the wrong unit's count. The count is the product's whole defence
   against a shortened chain, and here it is the count of *a* device rather than of *this* device.
2. **A record with no attribution at all.** A single capture handed to a third party - the ordinary case, a
   photograph of an access point in a report - carries `file, bytes, sha256, source, assessment, time, fw` and
   nothing that says which device observed it or which engagement it belonged to. The digest proves the bytes did
   not change; nothing proves whose observation they are.
3. **The station has nothing to match.** The station's device certificates name a label, and its C13 refuses a
   certificate for one label with a case from another. With a constant case id on every unit, the label is the
   only distinguishing fact, and the firmware never writes it or a unit id to the card, so a case cannot be tied
   to a physical unit by anything the device produced.
4. **A second engagement on the same unit continues the first one's count.** `hb_evidence_case_begin` is never
   called in production, so opening a new engagement does not change the case id, the chain directory or the
   high-water count. Every engagement a unit ever runs lands in one directory under one count.

## 4. The plan

1. **A unit id that is the whole factory MAC.** Add `hb_hal_unit_id()`, returning `QR-XXXXXXXXXXXX` (all six MAC
   bytes, 12 hex). Keep `device_id` exactly as it is - three bytes is right for an SSID suffix and wrong for an
   identity that must never collide. The MAC is read from eFuse by `esp_read_mac(ESP_MAC_WIFI_STA)`; nothing is
   burned and nothing is written to eFuse.
2. **A case id that cannot collide, and does not trust the clock.** `hb_evidence_case_new(name)` produces
   `C-<yymmdd>-<nnn>` when the clock is disciplined and `C-U-<nnn>` when it is not, where `nnn` comes from a
   monotonic counter in NVS that only increases and is written before the id is returned. The counter, not the
   date, is the uniqueness source - the same rule the records already apply to `time_unix`, which is only written
   when `hb_time_source_str()` says the clock is disciplined.
3. **Wire it where it ships.** `hb_evidence_init()` generates a case id when NVS holds none (or holds the old
   constant), so a unit that has just been flashed gets its own id without anyone pressing anything. `case_begin`
   keeps working for an explicit start (the station, a test) and is what a "new engagement" press would call when
   that exists.
4. **Put both in the record and in `case.json`.** The metadata JSON gains `"unit"` and `"case"`. `case.json`
   (`:305-315`) gains `"unit"` next to `"case"`, which is where a reader looks first.
5. **Say it in `docs/FORMATS.md`**, which is where a reader of a card goes.

## 5. Review of the plan, and the flaws it found

- **Adding fields to the record does not break old cards, and that must be said out loud.** The chain hashes the
  bytes that were written, and verify recomputes from the files, so a record written before this change still
  verifies after it. What changes is that new records carry two more fields. `FORMATS.md` says so.
- **A clock-derived case id would be a new instance of a defect this tree already fixed.** Records refuse to
  write a wall-clock time when the clock is undisciplined. A case id derived from the date alone would be wrong in
  the same way and worse - two units booting the same day with the same counter value would collide exactly when
  the clock is wrong. Hence the counter is authoritative and the date is decoration.
- **`hb_evidence_init` generating an id is a behaviour change with a blast radius.** Every host test that calls
  `hb_evidence_case_begin("CASE-9001", ...)` sets the id explicitly and is unaffected; a test that relies on the
  default `CASE-0001` is not. The tests are read before the change lands, and the failing direction is written
  first.
- **The high-water key becomes per-case, so old keys accumulate in NVS.** Each case id hashes to its own
  `ev_hw_%08x` key. That is correct for detection (a new case must not inherit the old count) and it leaves one
  15-byte NVS entry per case ever run. Bounded and small; noted rather than pruned, because pruning a high-water
  key is deleting the thing that detects a deletion.
- **Two units with a cloned MAC are not distinguishable by this.** The MAC is the only factory identity the part
  gives us; a cloned MAC defeats it. The station's certificate label is the layer that answers that, and the plan
  writes the unit id so the station has something to compare - it does not claim to replace the certificate.
- **Rejected: a unit id assigned by the station only.** It would leave every unit that has never been through the
  station with no identity, and the queue item is about records that exist today. The MAC-derived id is available
  on the first boot, before provisioning, and the station can add its label beside it.

## 5a. Two decisions the plan owed, made here

- **A MAC that is all zeros or all ones.** Some parts and some clones come up with `00:00:00:00:00:00` or
  `FF:FF:FF:FF:FF:FF`. Formatting either one gives every such device the same unit id, which is the exact failure
  this item exists to prevent, so `hb_hal_unit_id()` **refuses to fabricate an identity**: it returns
  `QR-UNASSIGNED` and the record says so. A record that says "this device does not know what it is" is honest and
  actionable; a record that says `QR-000000000000` on two different devices is a false statement that reads like a
  fact. The station's certificate label is what assigns identity to such a part.
- **The counter is load-bearing, so its failure mode is written down.** The case id's uniqueness comes from the NVS
  counter, and erasing NVS resets it - a reflashed unit would start again at 1 and could reuse a case id it has
  already used. Three things bound that: the generator seeds the counter from the number of directories already in
  `<root>/cases/` when the stored counter is missing, so a card that still holds cases pushes the sequence above
  them; the unit id is in every record, so two engagements that share an id are still attributable to different
  devices; and `FORMATS.md` says plainly that a case id is unique per unit and per card, not globally, and that
  erasing NVS plus wiping the card is what allows a repeat. Claiming global uniqueness would be the same kind of
  false statement as the fabricated unit id.

## 5b. The two holes in 5a, named before the code

**QR-UNASSIGNED has to survive the verifier, and there are three states, not two.** A field that reads
"QR-UNASSIGNED" is only useful if a verifier can tell it from a field that was never written and from a field that
was written over. So `FORMATS.md` will say, and the verifier will print, one of:

1. **absent** - the record predates unit ids. The verdict is "no unit recorded", which is neither a pass nor a
   tamper: the chain still verifies over the bytes it has, and the attribution is simply not there.
2. **QR-UNASSIGNED** - the device refused to name itself because its MAC is all zeros or all ones. The verdict is
   "unit refused", which is honest and leaves the station's C13 row not run, exactly as it does today for an
   unprovisioned device. It must not be read as a pass and it must not be read as a defect in the record.
3. **a unit id** - twelve hex characters. The station compares it with the certificate label; a mismatch is a
   finding about the engagement, not about the record.

A fourth case, a field changed after the fact, is already answered by the chain: the record's bytes are what the
head hashes, so an edited unit field is a broken chain, not a new unit. Blank is not a state at all - the writer
never emits an empty unit, and a reader that meets one reports it as absent rather than guessing.

**The seeding rule has a hole and it is the case the rule exists for.** A freshly flashed card has no `cases/`
directory, or an empty one, so "seed above the number of directories" seeds 0 and the first case id ends `-001`.
Two freshly flashed devices therefore both produce `-001` - and that is acceptable, because the case id is unique
per unit and per card, not globally, and the unit id in the record is what separates them. Three rules keep it from
being worse than acceptable: the counter starts at 1 and never goes down; a stored counter lower than the directory
count is raised to the directory count plus one, so a wiped card cannot pull the sequence backwards; and the
engagement key the station uses is the pair (unit, case), never the case alone. `FORMATS.md` says all of it in one
paragraph, including that erasing NVS and wiping the card together is what allows a repeat.

## 6. Tests, failing direction first

1. `hb_hal_unit_id()` returns twelve hex characters from the MAC, and two different MACs give two different ids.
   Written first as a test against the current tree, where the function does not exist, so it fails to build.
2. A record written after the change carries `"unit"` and `"case"`; the same record written before it (fixture)
   still verifies.
3. `hb_evidence_init()` on a store with no `case` key generates one, stores it, and a second init returns the same
   id; a new case takes the next counter value and never reuses one.
4. The old constant: a store holding `CASE-0001` is treated as unassigned and replaced, so a unit that has run
   the previous build stops sharing the constant.

## 7. What cannot be verified here

No physical board. Everything above is host-testable except the MAC read itself, which is compile-verified against
the target and exercised on the host through a stub. The unit id on a real part is a hardware row until a board
exists, and it is recorded as one.
