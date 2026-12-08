# ITEM 11n/11o: the key the device trusts has no reader

## The gap
`hb_trust_key_id()` and `hb_trust_fingerprint()` are public and called by nothing. The store holds the
key id and the fingerprint of the key the device trusts, and no screen shows either. The operator's
question is "which key am I trusting", and the product answers it nowhere - the trust state is drawn,
the identity of the key behind that state is not.

## The reader (designed, not yet in the tree)
On the mission page, in the trusted case, one note under the state:
`Trusted key 7, fingerprint starts 1f3a9c2e`.

- The id is what the evidence records carry, so it ties the screen to the record.
- The whole 64-hex fingerprint is wider than any card and unreadable in one look; the note gives the
  start and says it is the start, which is enough to compare against the card and not enough to fake.
- A note rather than a row, for the same reason the refusal sentence is a note: a row ellipsises at the
  card's width, and a fingerprint cut off mid-hex is worse than none.

## What blocks the frame
A sentence on a screen needs a frame from the shipping commit. The harness cannot yet produce a
TRUSTED store, so the branch that draws this note is a branch no frame can reach. Found while trying:

- The harness has no card. `hb_hal_storage_root()` is `/storage` and nothing can write there; the
  host HAL already honours `HB_STORAGE_ROOT`, so a fixture can point the root at a temp directory.
- With the root writable, `hb_config_set_str("trust.pem"/"trust.fp"/"trust.id")` lands and
  `hb_trust_fingerprint()` returns the seeded value, and a record file named
  `cases/case-1/captures/trust-key-<fp>.txt` is created before `hb_trust_init()`.
  `hb_trust_init()` still reports LOST (3): the card reads, the record for that fingerprint is not
  recognised. `chain_scan()` compares `want = "trust-key-<s_fp>.txt"` against the directory entry, so
  either `s_fp` at scan time is not the seeded string or the scan runs against a different case id.
  That needs one more look, not a guess.
- `hb_trust_replace()` is not a way around it: at LOST it returns HB_ERR_STATE, because it re-runs
  `hb_trust_init()` itself and does not see TRUSTED or LOST at that moment.

## Order of work
1. Find why the scan does not match the seeded record (print `s_fp` and the `want` name at scan time).
2. Seed the harness through the product path once it matches, so the fixture proves the same path the
   device walks, not a hand-written file.
3. Then the note, then the frame from the shipping commit.

Nothing in the tree was changed for this row yet: the app change and the fixture were reverted so the
tree stays clean until the state can be produced and framed.
