# Item 11p: replacing the trusted key from the console

Decided by the owner's reading, relayed by the parent: wire it as the console command. Cost to reverse: delete about
60 lines in `hb_console.c` and the sentence it keeps true. He can overturn it.

## Study

- `hb_trust_replace(key_id, pem, reason)` exists and already refuses with no key, refuses with no reason, only runs in
  state TRUSTED or LOST, and writes its chain record before it touches the store.
- The install path's refusal says "Replacing the trusted key is a separate action, from Settings or the console." The
  console had no such command, so the sentence promised something that did not exist.
- The first-use screen reads `inbox/trust.pem` from the card. The console reads the same file, so the operator compares
  one fingerprint in one place.
- Console writes go through `console_write()`: PIN, gate, effect record. That record is the elevation entry D37 asks for.

## Plan

`trust replace <key id> <reason...>`, behind the PIN and the gate, listed under the gated heading.
1. A line with no key id, a key id that is not a number, or no reason is refused before the gate, so nothing is
   recorded for something that never ran.
2. The body reads `inbox/trust.pem`; a missing or empty file refuses.
3. `hb_trust_replace` writes the chain record, then the store. An unwritable record refuses and leaves the old key.
4. The proof is a read-back: the fingerprint the store now holds equals the fingerprint of the file.

## Review (flaws found before building)

- The console suite cannot see the effect record on the host (the recording path is device-only). Elevation logging is
  held by `check_console.py`: every command under the gated heading must reach `console_write()`.
- A stub of the trust store in the console suite would test the console against its own assumption. The suite links the
  real `hb_trust.c` and the real evidence chain instead.

## Found while building: a defect the fixture hid

Linking the real chain showed that `chain_scan()` looks for a file named `trust-key-<64 hex>.txt`. The real writer files
that record as `trust-key-<first 6 hex>-<16 hex hash>.json` (seen on a file it wrote in the console suite). The scan never
matched, so a device that trusted a key at first use read its own store as CORRUPT after the next boot. `test_trust.c`
had a fixture that wrote the long name, so it passed. The fixture now writes the real shape (red: 7 failures on the
old scan), and the scan reads each record's `fingerprint` / `new fingerprint` line instead of trusting the name.
