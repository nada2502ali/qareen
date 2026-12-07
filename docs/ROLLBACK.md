# What a rollback looks like from this device, and where the detection stops

The boundary, in one sentence: **every rollback check this device has compares one value on flash
against another value on flash.** A restore that moves both together leaves the chain agreeing with
itself and the detector silent. The record count is a card-only-rollback detector and nothing more.

## What is detected

| what an attacker does | what notices | verdict |
| --- | --- | --- |
| deletes a case directory | the chain state lives beside `cases/`, so it still covers the records | -26 CHAIN_BROKEN |
| deletes the case directory and the chain state | the count kept outside the card, in NVS | -42 CHAIN_ROLLBACK |
| shortens the index and restores an older chain file | the same count | -42 CHAIN_ROLLBACK |
| restores a case written before the state moved out | the migration on first load, then the count | -41 clean once migrated, -42 if the count disagrees |
| leaves no count at all (NVS erased, or a card older than the count) | nothing can compare, and it says so instead of skipping | -46 CHAIN_NOCOUNT |
| empties a case | nothing is recorded, which is its own verdict | -44 NO_RECORDS |

## What is not detected

A **consistent-pair restore**: the chain state, the index, the artifacts and the NVS count all put
back to a point where they agreed. Every value the verifier reads is on flash, the restore moves all
of them, and the chain then agrees with itself. The device reports a clean chain because, from the
inside, it is one. This is not an oversight in the checks above; it is the shape of a check whose
two operands share a failure mode.

## What would catch it, and what this board has

- **eFuse monotonic bits.** The ESP32-S3 has eFuse, and this tree touches none of it: there is no
  `esp_efuse` call in `components/qareen/src`. Burning bits would put a count outside the flash image
  a restore covers. The user's standing instruction is that no fuse is burned on a real device, so
  this is available as a design and not as a build.
- **Flash encryption and Secure Boot v2.** They stop a modified or older *image* from running. They do
  not stop an older *data* partition: the data is not signed, and the same instruction forbids
  enabling either on a real device.
- **A secure element** holding a counter would settle it. The board has none, and the tree names
  none.
- **An RTC-backed counter.** The RTC domain does not survive power removal, and a rollback is
  performed with the power off, so a counter there is not an anchor.
- **A signed head checkpoint from the provisioning station**, carrying the count and the head, held
  off the card. This is the only thing available on this board that turns "the device cannot detect
  it" into "the recipient can": the device cannot tell a restored pair from the original, but a
  station that signed record 4 can tell that a case claiming 2 records is older than the last thing
  it signed.

That last path is half built and deliberately stopped there: `hb_evidence_verify` reads
`cases/<case>/chain.sig` and checks it against a key id (`hb_evidence_verify_head_sig`), and nothing
in the tree writes one (Q183). It is blocked on the provisioning decision - who holds the key, where
the checkpoint lives, how it is delivered - not on code.

## How to say it

This is a limit the device has, not a gap somebody forgot. A recipient told "the device checks its
own chain" will assume more than the device does; a recipient told "the device catches a card that
was put back on its own, and a signed count from the station is what catches a card and its settings
put back together" knows what they are holding.
