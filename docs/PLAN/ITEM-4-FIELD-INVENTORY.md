# The field inventory: first pass, nothing classified yet

The item asks for a test that fails when a field the device writes has no reader. The literal rule is enormous and
the value is in the classification, so this is the inventory first. **No write has been changed.**

## Method

The device persists JSON: the evidence record line, `chain.json`, `case.json`, the effect records and the boot
record all write keys through `snprintf`. The first pass is mechanical and covers exactly that shape:

1. every `"key":` occurrence in `components/qareen/src`, which is a writer;
2. for each key, every other literal occurrence of the same quoted word in `components/qareen/src`, which is a
   *candidate* reader.

That is a net, not an answer. Three ways it misleads, and every row below is subject to all three:

- A reader that parses by name holds the same literal, so it is found - but a reader that reads by position, or one
  that lives on the host side (the suites, the frames, the audit's tools), is not in this scan at all.
- A hit may be a different use of an ordinary word: `file`, `count`, `source`, `mode`, `name` all appear in code
  that has nothing to do with a record.
- A key written under two schemas (`unit` in the case file and in the record) is one row here and two fields there.
- The most common one: a reader that never spells the key. A key taken from a table, built by concatenation, or
  passed in as a parameter does not appear as a literal occurrence of the quoted word, so a field can have a real
  reader and still sit in the 30 below.

That last one was checked rather than assumed, because it decides how weak the negative is. Across
`components/qareen/src` there is no table of record key names, no key built by `snprintf` or `strcat`, and no
function that takes a record key as an argument: the tables that exist are the launcher's encoder and button names
and the public-key table, and the functions with a `key` parameter are the icon and key-value widgets. The record
writers format their keys as literals and the record reader, where it exists, reads literals too. So the negative
holds for this codebase - which is a different sentence from "the negative is safe", and the columns below still
say "no literal read" rather than "no reader" until each field has been confirmed by hand.

So a zero in this pass means "no literal read inside the firmware's own source", and nothing more.

## What the first pass found

52 JSON keys are written. 30 of them have no literal read anywhere in `components/qareen/src`:

| key | writes | first writer |
|---|---|---|
| `anchor` | 3 | `components/qareen/src/core/hb_evidence.c:424` |
| `authority` | 1 | `components/qareen/src/core/hb_gate_record.c:25` |
| `board` | 1 | `components/qareen/src/net/hb_web.c:96` |
| `boot_id` | 2 | `components/qareen/src/core/hb_effect.c:54` |
| `bytes` | 2 | `components/qareen/src/core/hb_evidence.c:577` |
| `clock_set` | 1 | `components/qareen/src/net/hb_web.c:97` |
| `count` | 2 | `components/qareen/src/core/hb_evidence.c:201` |
| `decision` | 1 | `components/qareen/src/core/hb_gate_record.c:24` |
| `device` | 1 | `components/qareen/src/net/hb_web.c:96` |
| `effect_name` | 2 | `components/qareen/src/core/hb_effect.c:50` |
| `effect_ran` | 1 | `components/qareen/src/core/hb_effect.c:51` |
| `free_kb` | 1 | `components/qareen/src/core/hb_gate_record.c:25` |
| `fw` | 4 | `components/qareen/src/core/hb_evidence.c:424` |
| `heap_low_kb` | 1 | `components/qareen/src/net/hb_web.c:97` |
| `mode` | 2 | `components/qareen/src/core/hb_effect.c:53` |
| `monotonic_ms` | 4 | `components/qareen/src/core/hb_effect.c:54` |
| `operator` | 2 | `components/qareen/src/core/hb_effect.c:53` |
| `outcome` | 1 | `components/qareen/src/core/hb_effect.c:50` |
| `proof` | 1 | `components/qareen/src/core/hb_effect.c:52` |
| `proof_kind` | 1 | `components/qareen/src/core/hb_effect.c:51` |
| `proven` | 1 | `components/qareen/src/net/hb_web.c:98` |
| `source` | 3 | `components/qareen/src/core/hb_effect.c:52` |
| `target` | 2 | `components/qareen/src/core/hb_effect.c:52` |
| `time_source` | 2 | `components/qareen/src/core/hb_evidence.c:579` |
| `time_unix` | 4 | `components/qareen/src/core/hb_effect.c:53` |
| `token` | 2 | `components/qareen/src/core/hb_effect.c:52` |
| `unit` | 3 | `components/qareen/src/core/hb_evidence.c:423` |
| `unproven` | 1 | `components/qareen/src/net/hb_web.c:98` |
| `unverified` | 1 | `components/qareen/src/net/hb_web.c:98` |
| `uptime_s` | 1 | `components/qareen/src/net/hb_web.c:97` |

The other 22 have at least one literal occurrence elsewhere, which may be a reader and may be a coincidence.

## The column you asked to be named explicitly

Fields written at boot and read only by the boot path itself close the loop trivially and prove nothing. The
candidates in the table above, to be confirmed one at a time rather than asserted:

- `boot_id`, `uptime_s`, `monotonic_ms`, `time_source`, `time_unix` - the time and identity of the write.
- `heap_low_kb`, `free_kb` - the state of the device at the moment of the write.

If a field's only reader is the code that formats it back for a human, it belongs in its own note: the loop closes
and nothing depends on the value being right.

## What has to happen before any change

1. Confirm each of the 30 by hand: who parses it, on which side, and is the hit a reader or a coincidence.
2. Do the same for the 22, because a hit is not a reader until it is read.
3. Then the fields this scan does not see at all: the NVS keys, the token files, the boot record and the case files
   written outside `hb_evidence.c`.
4. Only then the four columns: read on the device, read only by the host or the frames, read by nobody, unknown.

No write is edited, deleted or given a reader until the inventory exists and has been seen.
