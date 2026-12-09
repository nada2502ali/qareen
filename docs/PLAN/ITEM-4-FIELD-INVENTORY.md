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
