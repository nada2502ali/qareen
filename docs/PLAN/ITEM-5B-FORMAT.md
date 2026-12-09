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
- three verdicts, kept apart since Q214: `HB_ERR_CHAIN_UNCHECKED` when the key is not on this device,
  `HB_ERR_CHAIN_BROKEN` when the signature does not verify, `HB_ERR_CHAIN_UNSIGNED` when no checkpoint exists;
- Q371 added a fourth: a file of 4 bytes or fewer is `HB_ERR_CHAIN_UNREADABLE` with a sentence that says what it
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

## What is missing, and why I am not guessing it

The station's file is a byte-for-byte contract with a program that is not in this tree. Every unknown above is a
width or an ordering inside that contract, and a wrong one does not fail loudly: it produces a checkpoint that the
station refuses, or worse, one that a different reader accepts while disagreeing about where the signature starts.
The row itself calls this error class - "a checkpoint misread is a chain verdict that is wrong".

So the layout needs to come from the station's own specification, not from this side's reading of the row's field
list. The three unknowns that block implementation:

1. the magic's exact bytes and the version's width and value;
2. the width and endianness of the algorithm field and of the signature length;
3. what `head` contains, and therefore what the signature is computed over.

Everything else in this item can be designed now, and is below, so that the answer drops into a shape rather than
starting a design.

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

**Absence is proved, never inferred.** Q371's rule stays: no file open at the top of the block and none at the path
when the absence is claimed, or the verdict is not "unsigned".

**The writer.** New function in `hb_evidence.c` beside the reader, writing the QRCK1 blob into `chain.sig` for the
current case, taking the key id and the signature from its caller - the device does not sign its own head (Q96), so
the signature is an input, not something this function computes. It refuses to write when the chain does not agree
with the card, for the same reason the record writer does, and it writes to a temporary name and renames, so a power
cut cannot leave a half checkpoint where a whole one used to be.

**Tests, all on the host, no device:**

1. a QRCK1 blob built field by field in the station's layout, driven through the verifier: head matches, signature
   verifies, verdict is the verified one;
2. the same blob with one signature byte flipped: BROKEN, and the sentence says the signature did not verify;
3. a device with no key for the id: UNCHECKED, and the sentence says which key it cannot check;
4. the old shape, still read, with each of its verdicts;
5. a file of four bytes or fewer: UNREADABLE with the length in the sentence (Q371's case, kept);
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
