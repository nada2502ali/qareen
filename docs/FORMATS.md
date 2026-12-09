
## The capture format (QCAP, version 1)

One format for everything the device captures, because every capture feature
writes here and one reader has to be able to open all of it. Little-endian
throughout. `n` is the name length and `p` the payload length.

| offset | size | field |
| --- | --- | --- |
| 0 | 4 | magic, the ASCII bytes `QCAP` |
| 4 | 1 | version, currently 1 |
| 5 | 1 | kind: 1 sub-GHz, 2 infrared, 3 iButton, 4 NFC |
| 6 | 1 | flags, reserved and must be 0 |
| 7 | 1 | name length `n`, 1 to 32 |
| 8 | `n` | name, UTF-8, no terminator |
| 8+n | 4 | frequency in Hz, 0 when the kind has no carrier |
| 12+n | 2 | bit count |
| 14+n | 2 | protocol id from our own table, 0 when the kind has none |
| 16+n | 4 | payload length `p`, 1 to 4096 |
| 20+n | `p` | payload bytes |
| 20+n+p | 32 | SHA-256 over every byte before it |

The decoder is strict, and the strictness is the point: exact length, so a file
with trailing bytes is refused; a version it does not know is refused rather than
guessed at; a length outside the range is refused; and the trailing hash is
recomputed, so a capture edited after it was written is refused with a different
error than one that was never ours.

Kind decides what the middle fields mean, and no field is optional: a sub-GHz
capture carries its frequency and bit count, an iButton capture carries its ROM
in the payload and leaves the frequency at zero, and a reader that needs a field
the kind does not define gets a zero rather than a missing value.

Files live at `<root>/captures/<kind>/<name>.qcap`. The name is a file name, not
a path: separators, a leading dot and anything outside letters, digits, dash,
underscore, dot and space are refused before a path is built, so a capture name
cannot write outside its directory.

## The sealed record (QREC, version 1)

A record is the metadata the chain hashes: a JSON body the device writes and a verifier reads back. When it is
stored sealed (D134), the body goes inside the container and the record wraps it. Big-endian in the record header,
because the container header it must agree with is big-endian too.

| offset | size | field |
| --- | --- | --- |
| 0 | 4 | magic, the ASCII bytes `QREC` |
| 4 | 1 | record format version, currently 1 |
| 5 | 3 | zero, reserved |
| 8 | 4 | body length in bytes |
| 12 | 32 | SHA-256 of the body |
| 44 | ... | the container: `hb_seal(body)`, 48-byte header, 12-byte nonce, body, 16-byte tag |

The whole record is 44 bytes plus the container, which is 76 bytes plus the body.

**The digest is one number in two places.** The digest at offset 12 and the digest inside the container header
(container offset 16) are the same value, and the writer computes it once, writes it in both, then reads the
container header back and refuses the record if they disagree. A record whose two digests differ is a writer bug
that no reader should ever have to arbitrate, so it never reaches a card.

**An unknown version is refused by name, never guessed at.** A record that does not start with `QREC` is
`HB_RECORD_ERR_MAGIC`; a record whose version byte is not 1 is `HB_RECORD_ERR_VERSION`, decided from the header
before any crypto runs. No shipped build has ever written a sealed record - sealing arrives with D134 - so version 1
is the first format and there is nothing older to migrate. If a later build changes the body's shape it bumps the
version, and a build that reads the old version says so by name rather than parsing it as the new one.

**The three checks, and what each one is for.** The tag is keyed and covers the whole header and the whole payload: it
is the only check an attacker cannot satisfy, and it is what makes the refusal a tag refusal rather than a wrong
answer. The container header's digest is a hash of the **plaintext**, so an attacker holding only ciphertext cannot
recompute it - and because the digest sits in the AAD, changing it breaks the tag before the digest is ever compared.
The record header's digest is **outside the seal**: it is readable and writable by anything that can touch the file,
and it exists to catch a writer bug or a record-header edit, which it does by being compared with the plaintext after
the tag passes. So the record's integrity rests on the tag, the digest in the header is a second check inside the
seal that catches a class the tag does not (a writer that produced the wrong plaintext), and the digest outside the
seal catches nothing an attacker is prevented from doing - it catches the device itself being wrong.

**A record on the card is sealed, and a reader refuses a plaintext one by name.** The metadata file the writer
produces is a QREC record; a file that opens with `{` or `[` is a plaintext record and is refused as
`HB_RECORD_ERR_PLAINTEXT`, naming the record. The reader decides from the bytes, never from which code path wrote
them, so a writer that stopped sealing is caught on the next read (D137).

**The record header is not authenticated; the container inside it is.** An attacker who flips the version byte or
the length can only cause a refusal, because the bytes that decide anything are the ones the tag covers. That is why
the record header can stay readable: reading it is the only way to refuse an old record before spending a key
operation on it.

## Names on the card

The card is FAT, and the names are evidence, so they are written at full length:
`cases/<case>/captures/<stem>-<first 16 hex of the digest>.json` for an artifact,
`captures/<kind>/<name>.qcap` for a capture, `chain.json` for the chain's high-water state. The
digest in the name is what makes an artifact's name a fact about its bytes rather than a claim about
the order it was written in (Q142, Q184), and it is 16 characters before the extension.

That is longer than 8.3, so the firmware enables long file names (`CONFIG_FATFS_LFN_HEAP=y`). The
build used to have `CONFIG_FATFS_LFN_NONE=y`, which meant FatFs stored the same files as `AUTHZ-~1.JSO`
and `CHAIN.JSO`: names that are not the names the code asked for, that collide when two artifacts
differ only after the eighth character, and that no reader of this document could map back to a
record. `host/tests/check_names.py` reads the names out of the writer and the policy out of
`sdkconfig`, and fails when a name the code produces cannot be stored as written.

A card written by an earlier build keeps the truncated names it has. The device will not see those
files as the case it recorded - it will find no `chain.json` beside them - so such a card is read with
a workstation, not with this firmware. No device has shipped, so there is no card in the field; if one
ever exists, moving it forward is a migration with its own step, not a side effect of this setting.

## Who wrote a record, and which engagement it belongs to

Every record carries `"unit"` and `"case"`, and `case.json` carries `"case"` and `"unit"`.

- **`unit`** is the device's own identity, twelve hex characters from all six bytes of the factory MAC:
  `"unit":"QR-0123456789AB"`. The three-byte `device_id` used for the access-point name is a different, shorter
  value and is not this field.
- **`case`** is the engagement, and it is generated by the device rather than supplied by a caller:
  `C-<yymmdd>-<nnn>` when the clock has been disciplined, `C-U-<nnn>` when it has not. The trailing counter is the
  uniqueness source; the date is decoration, and an undisciplined clock never names a case.

**A case id is unique per unit and per card, not globally.** The counter lives in NVS and only goes up, and it is
raised above the number of directories already in `cases/` when the stored value is missing or lower, so a wiped
card cannot pull the sequence backwards. Two units that have both just been flashed both start at `-001`; the unit
id is what separates them, and the station's key for an engagement is the pair (unit, case), never the case alone.
Erasing NVS and wiping the card together is what allows a case id to repeat.

**A verifier reads `unit` in one of three states, and they are not interchangeable:**

| what the field holds | what it means | how it is reported |
| --- | --- | --- |
| absent | the record predates unit ids | "no unit recorded" - the chain still verifies over the bytes it has, and the attribution is simply not there |
| `QR-UNASSIGNED` | the device refused to name itself, because its MAC read as all zeros or all ones | "unit refused" - honest, and the station's C13 row stays not run, as it does for any unprovisioned device |
| `QR-` and twelve hex | a unit id | compared with the certificate label; a mismatch is a finding about the engagement, not about the record |

An edited field is a fourth case and needs no new state: the record's bytes are what the chain head hashes, so a
changed unit is a broken chain. A blank field is not a state either - the writer never emits one, and a reader that
meets one reports it as absent rather than guessing.

## What can change after a record is written, effect by effect

The chain records what happened. It cannot stop the world afterwards, so for every effect the question a verifier
has to ask is: what can change between the record and the reading, and what does the record give me to
reconstruct the state at the time. This is the table that answers it, one row per effect in the register.

| effect | what can change after the record | what the reader reconstructs it with |
| --- | --- | --- |
| `scoped_app` | the permission grants | the mode is recorded; the grants in force are not (Q360) |
| `radio_tx` | whether the authorising scope was still live | nothing: the scope lifecycle leaves no record (Q321 closed) |
| `deauth`, `jam`, `flood`, `cred_capture` | the same | the same (Q321 closed) |
| `card_write` | whether the file is still on the card | the proof digest ties the record to the bytes, not to their presence |
| `ir_tx` | nothing yet: gated at the hardware boundary behind a function nothing calls (Q154) | - |
| `erase` | everything: the state it destroyed is gone | nothing on the device; the record is the only account |
| `gpio_drive` | the pin level | neither record carries it (Q360) |
| `console_write` | the sequence of later writes | the chain order, which the reader must read in order |
| `lock_set` | the PIN | the sequence: a clear is itself a `lock_set` record |
| `baseline_set` | the RAM table, at every restart | `boot_id` in the authorisation record, and the proof's `baseline_add` or `baseline_forget` |

## The baseline: what an operator silenced, and for how long

`HB_EFFECT_BASELINE_SET` has no claim row and no capability bit, so its record is its only control. Two records
describe each change. The authorisation record carries `"effect":"baseline_set"`, the decision,
`"authority":"scope_token"`, the case, the operator, the scope, the time and `"boot_id"`. The outcome record
carries the same effect key and a proof of `baseline_add` or `baseline_forget` whose value is
`<ssid>/<security class>/<bssid>`.

So "what did this operator choose not to be told about" is a filter, not a reading: the records whose effect is
`baseline_set` and whose decision is `allow`, read for add or forget, and the silenced set is the adds minus the
forgets in chain order.

**A mark applies to one boot.** The baseline lives in RAM and is empty again after a restart, by design: a silence
that expires at reboot is safer than one that persists, because the operator re-affirms the decision instead of
marking a network known once and leaving it silent for months. The `boot_id` in the authorisation record is what
makes that readable. A record whose boot id is older than the chain's latest, with no matching mark after it,
means that network is not known on the device now. Without the boot id the chain would state a network is known
at a moment the device had forgotten it - false by the time it is read.

**The chain contains the networks the device has seen.** A baseline proof records the SSID and the BSSID of a
network an operator marked known. A BSSID can be located from public databases, so a chain from a device used
while travelling is a record of where that device has been. This is not hashed away: a hashed BSSID still
correlates across the records of one chain, so hashing would cost a verifier the ability to identify the network
while giving the operator almost nothing back. It is a fact an operator needs before handing a case over - an
operator who knows it can decide what to hand over, and one who does not has disclosed something they did not
choose to.
