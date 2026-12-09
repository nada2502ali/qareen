# Item 5b format: critical review of the plan

Reviewed: `docs/PLAN/ITEM-5B-FORMAT.md` at `00eb69e`, before any code. Each point says what the plan gets wrong or
leaves open, and what the plan should say instead. Two of them are new open questions and one is a hole in the test
list.

## What the owner's ruling settled, before the points below

The review was written against a plan that named the field widths as an open question. The ruling is that this build
defines them, as version 1, with the reasoning recorded and a reader that refuses a version it does not know by name.
That answer is now in the plan, and it closes two of the points below:

- **Point 3**, the magic colliding with an old-shape key id: closed by the layout's own note, which records that
  `QRCK` read as a little-endian key id is over a billion and key ids are small counters, so the constraint is written
  where key ids are allocated instead of being rediscovered.
- **Point 2**, which side writes the checkpoint: decided as the device writing what it received, with the cost stated
  (a card is never checkpointed until a station has seen it, and the format does not close the window between a head
  and its signature) and the alternative written down beside it.

The rest stand. Point 1 is the one that changes the test list, and point 4 is the one that keeps a sentence honest.

## 1. The hole that matters: no test in the plan can verify a signature

The plan's tests 1 to 3 assume a checkpoint whose signature verifies, one that does not, and a device with no key for
the id. None of those can be built from what is in the tree.

`hb_evidence_verify_head_sig` needs a key on the device, and the device has none: there is no `esp_ds` call under
`components/`, the DS key is behind the fuse decision, and the standing answer is B. So on the host there is no real
verification path to drive, and a suite that stubs the verifier proves the parser and nothing about the verdict - the
exact shape of instrument this tree has already been bitten by three times tonight.

What the plan should say: the suite splits the two facts.

- **Format and framing** are proved against the real parser and the real reader, with the verifier's answer as an
  input: every prefix length, the magic/old-shape decision, the algorithm field, the length field, the head's
  placement. This needs no key and is most of the risk.
- **Verdicts** are proved only as far as the tree can reach them: BROKEN and UNCHECKED already exist in the code path
  and are reachable with a stub verifier that returns one value; what cannot be proved here is that a real RSA-3072
  signature verifies, and the plan must say that plainly rather than let a green suite imply it.

That is one stub line in `stubs-allowed.txt` with its exit condition, and a sentence in the row.

## 2. Where does the signature come from, and when is the checkpoint written?

The plan says the writer "takes the key id and the signature from its caller - the device does not sign its own head".
That hides a question the item cannot answer alone: if the station signs the head, then either the device writes a
checkpoint it received, or it writes the head, the station signs that, and the device writes the blob afterwards.

These are different functions with different failure modes. The first is a file write of a finished artifact. The
second has a window in which the head on the card and the signature the station holds can disagree, and that window
is exactly what a checkpoint exists to close.

The plan must name this as a second open question for the owner, beside the field widths, because it decides the
function's shape and its tests.

## 3. "One reader, two shapes" - the magic has to be unable to look like a key id

The plan says a leading magic decides QRCK1 and anything else is parsed as the old shape. That is only safe if a
valid old-shape key id can never equal the magic. Key ids are small counters today, so it holds - but "holds because
the counter is small" is a property nothing enforces, and the plan should either pick a magic whose first byte cannot
be a small counter's low byte, or state the constraint where the key id is allocated.

## 4. Renaming into place on this card is weaker than the plan implies

"Writes to a temporary name and renames, so a power cut cannot leave a half checkpoint" is true of the file, not of
the directory: FAT on this card gives no directory fsync, so the rename can be lost after the data lands. The plan
should say the writer's guarantee is "never a half checkpoint at the final name", not "the checkpoint is durable",
and the reader already covers the rest by treating a short file as UNREADABLE rather than absent.

## 5. The 640-byte read buffer is a number with no derivation

The reader reads into `uint8_t blob[640]`. A QRCK1 blob with an RSA-3072 signature is 384 bytes of signature plus the
header, which fits - today. The plan should derive the buffer from the format's own constants once the widths are
known, and the truncation sweep should include a blob that exceeds the buffer, so the "too long" path has a test
rather than an assumption.

## 6. Backwards compatibility is a decision the plan makes silently

Keeping the old shape readable is the right call for cards written before this change, and the plan argues it - but
it does not say what it costs: a device that accepts both shapes will keep accepting the old one for as long as it
lives, so the old shape can never be retired by a station-side change alone. That belongs in the plan as a stated
cost with the alternative written down (refuse the old shape by name once every fielded card has been re-checkpointed,
which needs a count nobody has).

## What the review changes in the order of work

The plan's order stands, with two amendments:

1. the owner's answers now number two - the field widths and what `head` covers, and which side writes the
   checkpoint;
2. the test list is split into what the format proves and what the verdicts cannot prove here, and the second part is
   a sentence in the row rather than an implied green.
