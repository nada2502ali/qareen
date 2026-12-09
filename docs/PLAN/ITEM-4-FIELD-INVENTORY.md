# The field inventory

The item asks for a test that fails when a field the device writes has no reader. The literal rule is enormous and
the value is in the classification, so this is the inventory first. **No write has been changed.**

## Method, and the four ways the net misleads

Writers are the `\"key\":` occurrences in `components/qareen/src` - a key inside a C string literal, which is how
every record and every JSON body here is formatted. Candidate readers are plain `"key"` literals. The two forms are
distinguishable in this codebase, which is what makes the split mechanical at all.

It is still a net, not an answer:

- A reader that never spells the key - taken from a table, built by concatenation, or passed in as a parameter -
  would not appear. Checked rather than assumed: there is no table of record key names, no key built by `snprintf`
  or `strcat`, and no function taking a record key as an argument. The tables that exist are the launcher's encoder
  and button names and the public-key table; the functions with a `key` parameter are the icon and key-value
  widgets. So the negative holds here, which is weaker than "the negative is safe".
- A hit may be an ordinary word in unrelated code: `file`, `count`, `source`, `mode`, `name`, `scope`, `clock`.
- One key under two schemas is one row here and two fields there.
- A reader outside this repository is invisible to the scan entirely, and the record files leave the device.

Every "none found" below therefore means **no literal read inside this repository**. It does not mean no reader.

## The inventory

52 keys, written in seven schemas: the chain index line, the record metadata line, `case.json`, `chain.json`, the
effect record, the gate record and the web status body. Column 1 is read on the device; column 2 read only by the
host, the suites or the frames; column 3 no reader found in this repository; column 4 unknown.

| key | written in | read in this repository | column |
|---|---|---|---|
| `anchor` | case.json, record metadata | none found | 3 |
| `assessment` | record metadata | none found | 3 |
| `authority` | gate record | none found | 3 |
| `board` | web status | none found | 3 |
| `boot` | gate record | none found | 3 |
| `boot_id` | effect record, gate record | none found | 3 |
| `bytes` | record metadata | none found | 3 |
| `case` | case.json, gate record, record metadata | none found | 3 |
| `claims` | web status | none found | 3 |
| `clock` | effect record, gate record, web status | none found | 3 |
| `clock_set` | web status | none found | 3 |
| `count` | chain.json | hb_evidence.c:201 parses chain.json | 1 |
| `decision` | gate record | none found | 3 |
| `device` | web status | none found | 3 |
| `effect` | effect record, gate record | none found | 3 |
| `effect_name` | effect record, gate record | none found | 3 |
| `effect_ran` | effect record | none found | 3 |
| `file` | index line, other:hb_evidence.c, record metadata | hb_evidence.c:476, :909 parse the index line | 1 |
| `files` | web status | none found | 3 |
| `free_kb` | gate record | none found | 3 |
| `fw` | case.json, record metadata, web status | none found | 3 |
| `gated` | effect record | none found | 3 |
| `head` | chain.json | hb_evidence.c:201 parses chain.json | 1 |
| `heap_low_kb` | web status | none found | 3 |
| `lock_set` | gate record | none found | 3 |
| `mode` | effect record, gate record | none found | 3 |
| `monotonic_ms` | effect record, gate record, record metadata | none found | 3 |
| `ms` | index line | none found | 3 |
| `n` | index line | none found | 3 |
| `name` | case.json | none found | 3 |
| `observed` | effect record | none found | 3 |
| `operator` | effect record, gate record | none found | 3 |
| `outcome` | effect record | none found | 3 |
| `parser` | case.json, index line, record metadata, web status | none found | 3 |
| `proof` | effect record | none found | 3 |
| `proof_kind` | effect record | none found | 3 |
| `proven` | web status | none found | 3 |
| `refused` | web status | none found | 3 |
| `rules` | case.json, index line, record metadata, web status | none found | 3 |
| `schema` | effect record, gate record | none found | 3 |
| `scope` | gate record | none found | 3 |
| `sha256` | effect record, index line, record metadata | hb_evidence.c:909 parses the index line | 1 |
| `source` | effect record, record metadata | none found | 3 |
| `target` | effect record, gate record | none found | 3 |
| `time_source` | record metadata | none found | 3 |
| `time_unix` | effect record, gate record, record metadata | none found | 3 |
| `token` | effect record, gate record | none found | 3 |
| `unit` | case.json, record metadata | none found | 3 |
| `unproven` | web status | none found | 3 |
| `unverified` | web status | none found | 3 |
| `uptime_s` | web status | none found | 3 |
| `xfer` | web status | none found | 3 |

## What the table says

**Four keys are read on the device.** `count` and `head` are parsed out of `chain.json` at `hb_evidence.c:201`, and
`file` and `sha256` out of the index line at `hb_evidence.c:476` and `:909`. Those are the chain, and the chain is
the one thing the device checks.

**Forty-eight have no reader found in this repository.** That is not yet a verdict on any of them, because the record
files are uploaded off the device and the station that would read them is not in this tree - `tools/station` is a
README and nothing else. The web status body is served over HTTP to a client that is also outside the tree.

**The boot-written fields are worse than the shape you expected.** `boot_id`, `uptime_s`, `monotonic_ms`,
`time_source`, `time_unix`, `heap_low_kb` and `free_kb` are not read by the boot path either. Nothing in the tree
reads them at all. A field read only by the code that formats it would at least close the loop; these do not.

**`case.json` is written and never opened for reading.** `hb_evidence.c:421` creates it, `:423` fills it, and no
`fopen` in the repository opens it again. The case package is write-only in this tree.

**`n` and `ms` in the index line are written and parsed by nothing.** The index parser at `hb_evidence.c:909` reads
`file` and `sha256`; the two fields beside them have no reader.

## What the scan cannot see, named

- **NVS.** One writer and one reader wrapper in `hb_config.c` (`nvs_set_str` at `:76`, `nvs_get_str`), three call
  sites each. Small enough to do by hand, and not done yet.
- **The token files, the boot record and any case file written outside `hb_evidence.c`.** Not surveyed yet.

## What has to happen before any change

1. Split the 48 into: dead state that should be deleted, a write whose reader was never built, and a field whose
   reader is genuinely outside this repository - per field, with the evidence for each. Where the evidence does not
   settle it, the field goes in the unknown column rather than being forced.
2. The NVS keys and the files written outside `hb_evidence.c`.
3. Then the columns are complete, and only then does anything get a reader, a deletion, or a test.

## The second survey: NVS, and the files written outside `hb_evidence.c`

**NVS.** 16 keys, all through `hb_config_set_*` and `hb_config_get_*`. Fifteen pair with a getter. One does not:
`sta_ssid`, set at `hb_netmgr.c:157` and cleared at `:165`, with no `hb_config_get_str("sta_ssid")` anywhere and no
other reader in the tree. That is the first row this inventory can move out of "none found" and into a fact: the
SSID the device joined is stored, cleared, and never read back. It is either dead state or a reader that was never
built, and the code does not say which - the store is written from the association path, so the plausible reader is
a settings page that was never written.

**The other file writers.** Two besides the evidence store, and both have a reader:

- the upload store (`hb_store.c:139` writes, `hb_web.c:289` writes a chunk): read back at `hb_store.c:158` and
  served at `hb_web.c:176`. The loop closes on the device.
- the log (`hb_log.c:69`, `:304`): rotated at `:313` and read by nothing else in the tree. Its reader is whoever
  pulls the file off the device, which is a legitimate purpose and belongs in the second column, not the first.

**One reader that looks like a record reader and is not.** `app_mission.c:47` opens a file and reads it, and the
mission screen is the page that shows the chain; what it reads is a token blob for the first-use question, not a
record. Nobody should read that line as evidence that record bodies are parsed on the device.

## Where the classification stands

- **Column 1, read on the device:** `count`, `head`, `file`, `sha256`, plus the upload store's contents and the NVS
  keys that have a getter (15 of 16).
- **Column 2, read only off the device:** the log file. The record metadata, the effect record, the gate record, the
  case file and the web status body are candidates for this column, but the consumer is outside this repository and
  no evidence in the tree says one exists. They stay in "none found" until something outside can be named.
- **Column 3, no reader found:** `sta_ssid` is the only one that is a fact rather than a "none found". The 48 record
  keys are still "none found" for the reason above.
- **Column 4, unknown:** everything the tree cannot settle, which is most of the 48.

## The inventory is a gate now

`host/tests/check_fields.py` with `host/tests/field_inventory.txt`, run as the `fields` gate. The list holds one row
per field: `key|column|note`, where the column is `device`, `offdevice`, `none` or `unknown`. The gate compares the
list against the keys the source actually writes and refuses both directions:

- a key written in the source and absent from the list - a field nobody has classified;
- a key in the list that nothing writes - a claim about a field that no longer exists;
- a column that is not one of the four, a row with the wrong number of fields, a key listed twice;
- an empty list, or a source with no writer in it: a scan that compares nothing to nothing is not a pass.

Proved in both directions before it was wired, on copies of the list rather than by editing the tree: dropping the
`anchor` row fails with the file and line the key is written at (52 written, 51 listed); adding a row for a field
nothing writes fails naming it (52 written, 53 listed); an empty list fails as NOT RUN; a made-up column fails by
name. Then the real list: 52 fields, 52 listed, device 4, offdevice 0, none 48, unknown 0.

The counts in that line come from the rows, not from this paragraph. What the gate does not do is judge the column:
`none` is a claim a person made and the gate only keeps the claims equal to the writes, which is the part that
decays when nobody is looking.

## The mapping onto the audit's table

The audit counts 57 fields across five schemas; this inventory counts 52 distinct names. The two totals are not
comparable and neither is wrong: a name written in three schemas is one row here and three there. Every row of mine
is mapped below onto the audit's verdict, and where the two disagree both are written.

| field | written in | audit table |
|---|---|---|
| `anchor` | case.json, metadata | dead: the literal is "none" at the format string, so the field cannot carry information |
| `assessment` | metadata | reader never built, and it cannot be consumed until the scope id it copies is fixed |
| `authority` | authz | reader never built |
| `board` | web status | the web status body, served to a client outside this tree |
| `boot` | authz | reader never built: the field exists because a client could not tell, and there is still no client |
| `boot_id` | authz, effect | read by nobody, not even the boot path |
| `bytes` | metadata | reader never built: compare it to the size on the card, which catches a truncated capture |
| `case` | authz, case.json, metadata | reader never built: a station consumes it to know it has the right directory, and the file is not chained, so consuming it proves nothing yet |
| `claims` | web status | the web status body, served to a client outside this tree |
| `clock` | authz, effect, web status | reader never built, same |
| `clock_set` | web status | the web status body, served to a client outside this tree |
| `count` | chain.json | chain.json, parsed at hb_evidence.c:201 - the chain is the one thing the device checks |
| `decision` | authz | reader never built: the verdict is the whole point of the record |
| `device` | web status | the web status body, served to a client outside this tree |
| `effect` | authz, effect | reader never built: the pair with effect_name is what makes a record legible without the firmware enum |
| `effect_name` | authz, effect | reader never built, same pair as effect |
| `effect_ran` | effect | reader never built: split from observed so a reviewer can tell "it happened and nobody watched" from "it did not happen", and no reader makes the distinction |
| `file` | index line, metadata, other | the index line, parsed at hb_evidence.c:476 and :909; in metadata the audit calls it consume, and nothing compares it to the artifact name |
| `files` | web status | the web status body, served to a client outside this tree |
| `free_kb` | authz | reader never built, after "unknown" is expressible in the field |
| `fw` | case.json, metadata, web status | dead in metadata, kept in case.json |
| `gated` | effect | reader never built |
| `head` | chain.json | chain.json, parsed at hb_evidence.c:201 |
| `heap_low_kb` | web status | read by nobody |
| `lock_set` | authz | reader never built |
| `mode` | authz, effect | reader never built, same |
| `monotonic_ms` | authz, effect, metadata | reader never built: with time_unix it orders two records written in the same second |
| `ms` | index line | reader never built: verify could refuse a record whose ms goes backwards |
| `n` | index line | reader never built: compare it against the chain length at that line, which is the check that would catch a spliced index |
| `name` | case.json | reader never built, and it is in the file that is not chained |
| `observed` | effect | reader never built, the other half of the same split |
| `operator` | authz, effect | reader never built, same |
| `outcome` | effect | reader never built: the effect record outcome |
| `parser` | case.json, index line, metadata, web status | dead in the index line and in metadata, kept in case.json |
| `proof` | effect | reader never built |
| `proof_kind` | effect | reader never built, and this is the field a recipient misreads as "did not happen" |
| `proven` | web status | the web status body, served to a client outside this tree |
| `refused` | web status | the web status body, served to a client outside this tree |
| `rules` | case.json, index line, metadata, web status | dead in the index line and in metadata - three copies of one fact - and kept in case.json, where the audit says a station consumes it |
| `schema` | authz, effect | reader never built: a reader that does not know the version cannot parse the rest |
| `scope` | authz | reader never built, same |
| `sha256` | effect, index line, metadata | the index line, parsed at hb_evidence.c:909; the metadata copy has no reader and nothing compares the two |
| `source` | effect, metadata | reader never built: the only field that says which app produced the record |
| `target` | authz, effect | reader never built: a question an incident review asks first |
| `time_source` | metadata | reader never built: it says whether the time can be trusted |
| `time_unix` | authz, effect, metadata | reader never built: the operator timeline is the first question asked of a bundle |
| `token` | authz, effect | reader never built, same |
| `unit` | case.json, metadata | reader never built |
| `unproven` | web status | the web status body, served to a client outside this tree |
| `unverified` | web status | the web status body, served to a client outside this tree |
| `uptime_s` | web status | read by nobody, not even the boot path |
| `xfer` | web status | the web status body, served to a client outside this tree |

**Where the two disagree.**

- `file` and `sha256` are read on the device here, because the index parser reads them at `hb_evidence.c:476` and
  `:909`. The audit has the index copies read and the metadata copies as consume. Both are true: the row says read,
  and its note says the metadata copy has no reader and nothing compares the two.
- `rules`, `parser` and `fw` are dead in the index line and in metadata and kept in `case.json`. One row here,
  three schemas there, two verdicts.
- The audit's `pin_set` has no writer left in the tree - it is the schema-1 name for `lock_set` - so it is not a row
  here. That is part of why 57 and 52 are different numbers, and the rest is the per-schema counting.

## The three verdicts

**`sta_ssid` is dead.** Set at `hb_netmgr.c:157`, cleared at `:165`, read nowhere in the tree and not by any other
API either. The firmware stores the network it joined for nobody.

**`case.json`.** I believe the device writes it for the station: case, unit, name, rules, parser and firmware are
exactly what a station needs to know it is looking at the right directory, and nothing on the glass ever shows them.
The file is created at `hb_evidence.c:421`, filled at `:423`, and no `fopen` in this repository opens it again. So
either the station reads it and its reader is outside this tree, or the device writes a file it has no use for. My
reading is the first, and the real defect in it is the one the audit already found: the file is not chained, so a
station that consumes it proves nothing about the case it names.

**`n` and `ms` are not noise.** They are the record's position in the chain and the monotonic time it was written at,
and they are the two numbers the audit already names the checks for: compare `n` to the chain length at that line,
which catches a spliced index, and refuse an `ms` that goes backwards. A reader never built, not a field to delete.

## The boot fields, as a question for the audit

`boot_id`, `uptime_s`, `monotonic_ms`, `time_source`, `time_unix`, `heap_low_kb` and `free_kb` are read by nothing in
the tree, not even the boot path. Whether that is a defect or the intended shape is not this inventory's to decide:
a record written for a reader that does not exist yet may be exactly what it is meant to be. It goes to the audit as
a question, and the inventory marks those rows `unknown` rather than `none`.

## Where the columns stand

52 fields: **4 device**, **0 offdevice**, **33 none**, **15 unknown**.

The zero in the offdevice column is itself the finding: nothing the device persists is read by the host, the suites
or the frames. The frames are rendered from fixtures, not from records, so a record field cannot be exercised by the
harness at all.

## The NVS keys are in the same gate

The gate scans one store down as well: every key set through `hb_config_set_*` is a row named `nvs:key`, and the
same two directions are refused. Sixteen keys, fifteen with a reader, one without - and the one without is now a row
the gate holds rather than a sentence in this doc:

    nvs:sta_ssid | none | dead: stored at hb_netmgr.c:157, cleared at :165, and never read back

The totals with both stores: 68 fields, 19 device, 0 offdevice, 34 none, 15 unknown.

## The two counts, settled by the audit

The register patch of 56f92e0 decided the question this doc raised: the table counts per schema, not per distinct key
name, because the finding's question is per record - a name in metadata and the same name in the index are two
promises to two different readers, and collapsing them hides the record that has no reader at all. A distinct-name
count answers a different question and belongs beside it as a second figure, never instead of it. This inventory is
that second figure: 52 distinct record names, 68 with the config store's keys.

The same patch corrected its own stale counts (Q509), gave `n` and `ms` the two obligations the missing reader would
have carried (Q510), and verified the zero in the offdevice column rather than relaying it (Q511).
