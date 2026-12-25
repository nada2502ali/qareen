---
id: design-unsealed-records
type: design
aliases: [unsealed-records, D23, Q652]
---
# Unsealed records: the design

## The decision

The owner answered "براحتك" on 2026-12-25, which under the standing delegation for this project's engineering calls
means the main agent decides, and it decides: **the evidence record is written with no seal, and every surface that
shows it says NOT SEALED in words, with the reason. No test key is ever used to make a record look sealed. The seal
becomes real only when the station exists and a board is provisioned.**

This is the third part of Q652 - "the refusal when nothing is provisioned, which is what the tree does today and must
become the stated behaviour rather than the accidental one" - answered. Q669's orphan is answered by the same change:
nothing is refused, so nothing is left half-written.

## What the tree does today, and what changes

Today `hb_evidence_write()` seals every record into a `QREC` container and **refuses to write at all** when the seal
fails (`hb_evidence.c:930-940`). On an unprovisioned board there is no eFuse HMAC key, so the seal fails, so every
record is refused - after the artifact has already been written to the card (`:910`), which is the orphan Q669 names.
A plaintext record is not merely unlabelled, it is rejected by name: `hb_record_accept()` returns
`HB_RECORD_ERR_PLAINTEXT` for anything that opens with `{` or `[`.

The assumption behind both is that an unsealed record is worthless. The decision says the opposite: an unsealed record
that says it is unsealed is worth exactly what it is - the bytes this device wrote, not vouched for by anything - and
that is more than a refusal, which leaves a person with nothing.

| | today | after |
| --- | --- | --- |
| unprovisioned write | refused after the artifact lands | written, unsealed, labelled |
| the record's own bytes | no field says how it is vouched for | `"seal":"sealed"` or `"seal":"none"` with `"seal_why"` |
| the reader | a plaintext record is an error | a plaintext record with `"seal":"none"` is accepted **as** plaintext and named so |
| the chain | hashes the sealed bytes | hashes whatever was written, either kind |
| a surface showing it | nothing to show | NOT SEALED, with the reason, in words |

## The record's own words

`meta_format()` gains two fields, written into the metadata before anything is hashed:

- `"seal":"sealed"` or `"seal":"none"` - which this record is, decided at write time, never inferred later.
- when `"none"`: `"seal_why":"not provisioned"` - the reason in a fixed vocabulary, not a sentence, so a reader can
  branch on it and a checker can hold it.

The field is inside the bytes the chain hashes, so a record cannot be relabelled after the fact without breaking the
chain. That is the whole point of putting it there rather than in the filename.

## The writer

1. Ask the seal key whether it is available (`hb_seal_key_read`), without using a test key: the host build's
   `HB_SEAL_TEST_KEY` path stays exactly where it is, inside `#ifdef HB_HOST_BUILD`, and no device path can reach it.
2. Available: seal as today, `"seal":"sealed"`, chain the sealed bytes.
3. Not available: write the plaintext metadata with `"seal":"none"`, chain those bytes, and record the kind on the
   evidence state so the page can say it without re-reading the card.
4. A seal that fails for any other reason - a full card, a bad container - is still a refusal: the difference between
   "nothing provisioned" and "something broke" is the difference between a stated limit and a defect.

## The reader

`hb_record_accept()` keeps refusing plaintext by default. It gains one rule: plaintext bytes are accepted **as
plaintext** only when the body parses and carries `"seal":"none"`. Then it returns `HB_RECORD_OK` with
`HB_RECORD_KIND_PLAINTEXT` and the body, so the caller has the content and the kind in one answer. Anything else that
opens with `{` or `[` stays `HB_RECORD_ERR_PLAINTEXT`: the rule is "this record says what it is", not "this file is
JSON".

The verifier (`hb_evidence.c:1279`) reports the kind for every record it walks, and its summary line counts sealed and
unsealed separately. A chain of unsealed records verifies as a chain - order and content - and says in the same line
that it does not prove who wrote it.

## The surfaces

Three, and all three read the kind rather than assuming:

- **the record's header** - the file itself, as above;
- **on screen** - the evidence line wherever a record's state is drawn (the mission screen's last-save row, the logs
  page's record line, and DEAUTH WATCH's evidence row when it lands): `NOT SEALED - no provisioning` in place of
  `sealed`;
- **export** - whatever writes records out carries the same word per record, and the export's header says how many of
  its records are unsealed.

## What this does not do

- It does not make an unsealed record verifiable. The chain proves order and content; the label says the rest is
  missing. No surface may use the word "verified" for an unsealed record.
- It does not weaken the sealed path. A provisioned board writes sealed records exactly as today.
- It does not put a key anywhere new. The seal is the eFuse HMAC key at provisioning, and nothing else.

## When provisioning lands

A card will hold both kinds. The kind is per record and inside its bytes, so a mixed card is not a contradiction: the
verifier reports "14 records, 9 sealed, 5 unsealed (written before provisioning on 2026-12-25)". The label does not
change retroactively, and no migration rewrites old records - a record is what it was when it was written.

## The gates

| gate | reads | red direction |
| --- | --- | --- |
| `test_evidence` (existing) | the writer on a board with no key: a record is written, its bytes carry `"seal":"none"`, the chain holds them, and the state says unsealed | remove the unsealed branch and the write is refused again - the suite fails on the record it cannot read |
| `test_record_accept` (existing) | plaintext with `"seal":"none"` accepted and named; plaintext without it still refused by name | drop the field from the fixture and the accept must fail |
| a new copy check | no surface prints "sealed" for a record whose kind is plaintext | draw the sealed word over an unsealed record and the check fails |
| `check_stubs` / the key path | `HB_SEAL_TEST_KEY` appears only under `#ifdef HB_HOST_BUILD` | a device build that can reach it fails the existing strict-compile and seal-key gates |

## Open, and not this design

The provisioning station itself (Q652 parts 1 and 2: the ceremony and the device-side verification key) is unchanged
and unbuilt. This design makes the absence honest instead of fatal; it does not close Q652.
