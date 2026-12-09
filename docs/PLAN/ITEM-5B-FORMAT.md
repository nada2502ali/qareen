# Item 5b, the format half: QRCK1 read and written here

Status: plan. Nothing implemented. One decision is open and it is not mine to make - see "What is missing" below.

## What the station needs

From queue row 5b, unchanged:

> The checkpoint this tree writes and reads today is a 4-byte little-endian key id followed by the signature, with no
> magic and no head (`hb_evidence.c:849-862`). The station's format is magic, version, key id, algorithm, signature
> length, signature, head. It refuses the old shape by name and prints what it read instead, so one run after this
> lands says whether the two agree.

The station has finished its side and waits on three things from the firmware: a DS RSA-3072 key with its key id, a
readback of that key id and the protection bits, and this writer. C14 needs a QRCK1 checkpoint signed under that key.
All three or none.

## What exists in this tree today

The read side only, and only for the old shape. `hb_evidence.c`, in the chain verifier:

- the file is `<root>/cases/<case>/chain.sig`;
- the whole file is read into a 640-byte buffer;
- `blob[0..3]` is the key id, little-endian, read byte by byte;
- `blob[4..]` is the signature, handed to `hb_evidence_verify_head_sig(blob + 4, got - 4, key_id)`;
- three verdicts, kept apart since Q214 closed: `HB_ERR_CHAIN_UNCHECKED` when the key is not on this device,
  `HB_ERR_CHAIN_BROKEN` when the signature does not verify, `HB_ERR_CHAIN_UNSIGNED` when no checkpoint exists;
- Q371 closed added a fourth: a file of 4 bytes or fewer is `HB_ERR_CHAIN_UNREADABLE` with a sentence that says what it
  read, because "present and unusable" is not "absent".

There is no writer anywhere under `components/`: `grep -rn checkpoint` finds the reader, the verdict names and the
comments, and no `fopen(..., "wb")` on `chain.sig`. So "the writer" in row 5b is a new thing, not a change to an
existing one.

## The format, as far as it is written down

| field | written down? | notes |
| --- | --- | --- |
| magic | order only | the row names it; its bytes are not recorded here |
| version | order only | ditto |
| key id | yes, 4 bytes little-endian, from the old reader | whether QRCK1 keeps that width is not recorded |
| algorithm | order only | presumably names RSA-3072 or an id for it; not recorded |
| signature length | order only | width not recorded |
| signature | yes in length terms | RSA-3072 means 384 bytes |
| head | order only | what it covers - the chain head hash, the count, both - is not recorded |

## The format, defined here as version 1

The station's field list records an order and no widths. Rather than guess a contract with a program that is not in
this tree, this build defines the format itself, as version 1, with the reasoning for each choice written down. A
station that already writes QRCK1 is then a different version rather than a silent disagreement: the reader refuses a
version it does not know by name, and nothing misreads.

All multi-byte fields are little-endian, matching the key id the old shape already used.

| offset | field | width | value in version 1 | why |
| --- | --- | --- | --- | --- |
| 0 | magic | 4 | `QRCK` (0x51 0x52 0x43 0x4B) | four printable bytes that read as the name; a small key id can never equal them, see below |
| 4 | version | 1 | `1` | one byte is enough for a format that changes by adding a version, not by counting |
| 5 | key id | 4 | little-endian, the id of the key the station signed with | the width the old shape already used, so the reader's key lookup does not change |
| 9 | algorithm | 1 | `1` = RSA-3072 with SHA-256 | one byte, and a value this build does not have is a refusal by name, not an assumption |
| 10 | signature length | 2 | `384` for algorithm 1 | two bytes because a signature length is a count of bytes and 384 does not fit in one |
| 12 | head | 32 | SHA-256 of the chain head | fixed width: a hash whose length varies cannot be signed over unambiguously |
| 44 | signature | signature length | the station's signature over the signed region | last, so the region it covers is everything before it |

Total for algorithm 1: 44 + 384 = **428 bytes**.

**What the signature covers, exactly.** The signature is over bytes 0 through 43 inclusive: magic, version, key id,
algorithm, signature length and head, in that order, and nothing else. The signature field itself is not covered,
which is what lets the region be defined without the signature and keeps a reader from having to guess where it
starts. This is stated here because a signature that covers the wrong range still verifies: it is the failure nobody
sees, and the truncation sweep below is what proves the range.

**Why the magic cannot collide with an old-shape key id.** An old checkpoint's first four bytes are a key id. Read as
little-endian, `QRCK` is 0x4B435251, which is over a billion; key ids are small counters. The collision is impossible
in practice and the constraint is written here rather than left to be rediscovered, so that whoever allocates key ids
knows the boundary.

**Refusals, each by name and each with what was read:**

| what the file is | verdict | sentence says |
| --- | --- | --- |
| no file | `HB_ERR_CHAIN_UNSIGNED` | no signed head checkpoint, proved by the path being absent |
| first four bytes `QRCK`, version not 1 | `HB_ERR_CHAIN_UNREADABLE` | the version it read, and that this build reads version 1 |
| algorithm not 1 | `HB_ERR_CHAIN_UNREADABLE` | the algorithm id it read, and that this build has only RSA-3072 |
| signature length not what the algorithm implies | `HB_ERR_CHAIN_UNREADABLE` | the length it read and the length the algorithm implies |
| shorter than 44 bytes, or shorter than 44 plus its own signature length | `HB_ERR_CHAIN_UNREADABLE` | the byte count it read (Q371 closed's rule: present and unusable is not absent) |
| longer than the format allows | `HB_ERR_CHAIN_UNREADABLE` | the byte count it read, and the maximum |
| not `QRCK` | parsed as the old shape, with all four of its verdicts | which shape it read |

**Which side writes it.** The device writes the checkpoint it received: the station signs, the device validates and
writes. The model is that the device records and the station attests, so the chain is intact on the card at all times
and an unattested chain looks exactly like one. The cost is that a card is never checkpointed until a station has seen
it, and the window between a head and its signature is not something this format closes. The round trip that would
close it is queue row 40, with its own cost, rather than an alternative kept alive in this document.

**What the write does not promise.** The writer writes through a temporary name and renames, so a power cut never
leaves a half checkpoint at the final name. It does not promise durability: FAT on this card gives no directory
fsync, so the rename can be lost after the bytes land. That constraint is queue row 41 on the card workstream, and
the mitigation today is the reader's verdicts - a short file is unreadable, an absent file is unsigned with the
absence proved, and neither is silent.

## Design that does not depend on the unknown bytes

**One reader, two shapes, no guessing.** `hb_evidence_verify_head_sig` and the verifier keep one entry point. The
reader asks the file what it is: a leading magic decides QRCK1, and anything else is parsed as the old shape. That
ordering is the safe one - a QRCK1 file cannot be mistaken for an old one, because its first four bytes are a magic
rather than a key id that happens to look like one, and an old file cannot be mistaken for QRCK1 unless it begins
with the magic, which the station's own reader also refuses.

**The old shape keeps its verdicts.** A card written before this change must not become unreadable by it: an old
checkpoint still yields UNCHECKED, BROKEN or a verified head exactly as it does now, and its sentence says which
shape it read. That is the same rule the console already follows for old cases.

**The old shape is refused by name when it is offered to the station's path.** Row 5b says the station refuses the
old shape and prints what it read instead; the firmware's sentence should be equally specific, because the operator
who copies a checkpoint to the station is the person who needs to know which shape they have.

**Absence is proved, never inferred.** Q371 closed's rule stays: no file open at the top of the block and none at the path
when the absence is claimed, or the verdict is not "unsigned".

**The writer.** New function in `hb_evidence.c` beside the reader, writing the QRCK1 blob into `chain.sig` for the
current case, taking the finished blob from its caller and validating it against the layout above before writing a
byte - the device does not sign its own head (Q96), so the signature is an input, not something this function
computes, and a blob this build cannot read is a blob it does not write. It refuses to write when the chain does not agree
with the card, for the same reason the record writer does, and it writes to a temporary name and renames, so a power
cut cannot leave a half checkpoint where a whole one used to be.

**Tests, all on the host, no device:**

1. a QRCK1 blob built field by field in the station's layout, driven through the verifier: head matches, signature
   verifies, verdict is the verified one;
2. the same blob with one signature byte flipped: BROKEN, and the sentence says the signature did not verify;
3. a device with no key for the id: UNCHECKED, and the sentence says which key it cannot check;
4. the old shape, still read, with each of its verdicts;
5. a file of four bytes or fewer: UNREADABLE with the length in the sentence (Q371 closed's case, kept);
6. no file: UNSIGNED, with the absence proved;
7. the writer: round-trip through the reader, and a refusal when the chain disagrees with the card;
8. a truncation sweep: every prefix length of a valid QRCK1 blob must produce a verdict and a sentence, never a read
   past the buffer and never a verdict that claims agreement.

Test 8 is the one that matters most and the one a format change usually skips: a truncated checkpoint is what a
power cut during a write produces, and the reader's job is to say so rather than to read whatever follows in memory.

## What stays blocked, and is not a defect here

The DS RSA-3072 key, its key id and the readback of the protection bits need a fuse burned on a real device. The
standing answer is B: no fuse is burned. There is no `esp_ds` call anywhere under `components/`, so the readback
cannot be produced in this tree at all. C13 and C14 stay not-run on the station until the owner says a bench unit may
be burned. This item lands the tree half - writer, reader, tests - and says so in its own row.

## Order of work

1. this plan, committed;
2. critical review of it, committed separately, before any code;
3. the layout constants, once the station's specification supplies them;
4. the reader accepting both shapes, with tests 4, 5, 6 and 8;
5. the writer, with tests 1, 2, 3 and 7;
6. the queue row closed with the gate count and what stays not-run.
