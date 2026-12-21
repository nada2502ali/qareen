# Provisioning, device identity and revocation

This is the S4 format, written before the code, the way the bundle was. Every claim
about what the device can do today comes from the firmware tree at its current
head (as delivered, commit 90a0486), with the file and line.

## 1. Two keys, and only one of them exists

**The station key** exists. `keygen` makes an ECDSA P-256 key; it signs receipts and
nothing else. Its fingerprint is the trust anchor, and `verify` refuses a package
without it.

**The device key does not exist.** On hardware the firmware returns no keys at all:

- `hb_crypto.c:39` `hb_crypto_keys()`: "The shipped firmware carries no key: an
  unprovisioned device refuses every manifest and every evidence head instead of
  trusting a key from the tree." Returns 0 on a device.
- `hb_crypto.c:57` `hb_crypto_evidence_keys()`: the same, for the evidence key.

And the mechanism is not decided, in the firmware's own words:

- `hb_keys.h:17-27`: "NEXT DESIGN TASK, not done here: how a real device gets its
  key. Two candidates, and neither ships without research and a comparison first -
  an ESP32-S3 DS blob (hardware-protected key, needs the ESP-IDF DS provisioning
  flow and a host-side signing service) or an NVS-stored public key written by a
  first-boot ceremony (needs a physical trust path and a recovery story for a
  re-flashed device)."

So today nothing binds a record to a device, which is why C13 reports itself as not
run rather than passing. That is not a gap in the station; it is the state of the
device, and the station says so instead of implying otherwise.

## 2. The label stays a label

The device id is a string the board makes up from its own MAC:

    snprintf(s_board.device_id, ..., "QR-%02X%02X%02X", mac[3], mac[4], mac[5]);
    -- hb_hal_board.c:71

Twenty-four bits, readable by anything that can see the access point, and a cloner
copies it by setting a MAC address. It is a name, not a claim.

What makes it evidence is a certificate: the station's signature over the pair (this
label, this public key). The binding is the evidence. The string is not, and nothing
in the station may treat the string as if the certificate had made it true.

Two failures follow, and they are different:

- **A case with no certificate.** The label in the record is unbound. C13 does not
  pass and does not warn; it says the record is not bound to a device and names
  what would bind it. An unbound case is not a worse case, it is a different kind
  of object, and a report that blurred the two would be the failure this whole
  station exists to prevent.
- **A certificate and a record that disagree.** The certificate says the key belongs
  to `QR-0A1B2C`; the record says `QR-1122334`. The station refuses and prints both
  values. It does not pick one, and it does not treat the case as belonging to the
  certificate's device: either the case was copied onto another unit's storage, or
  the certificate was issued against a label the device did not report, and from the
  station's side those look the same. Choosing the friendlier reading is how a
  record gets moved between devices without anyone noticing.

## 3. What the firmware has to provide, and one place the document and the tree disagree

Three firmware facts, none of them in the tree today. I do not write firmware; these
go to the owner through the parent.

1. **A device key the device can use, or a public key it can report.** Undecided per
   `hb_keys.h:17-27`. The choice matters to the station: a DS key is not readable, so
   a stolen device is a signing oracle until it is revoked; an NVS key can be
   extracted by whoever has the flash, which makes revocation mandatory rather than
   procedural.
2. **A readback of the key's identity and protection state** (key id, and whether the
   block is write- and read-protected), so the station records what it actually
   burned rather than what it intended to burn. The design document's step 4 needs
   this and nothing in the tree does it.
3. **The signed head**, and here the document and the tree say opposite things:
   - Design document, section 2 step 5 and section 3: the *device* signs the head
     with its DS key, and the checkpoint object is signed by the device key.
   - `hb_evidence.c:840-842`: "The device must not sign its own head: a provisioning
     station's signature is the thing worth having, and this build carries no such
     key (Q96)."

   **Ruled: both, and they are not alternatives.** The device signs the head with its
   own key; the station countersigns with its P-256 key. They answer different
   questions. The device's signature is attribution: this device produced these
   records, so a copy of the card is not evidence from another device. The station's
   signature is standing: this case was examined, at this time, with this result. Drop
   either and the record loses a property it cannot get back.

   The tree's line is a statement about this build carrying no key, not a principle:
   correct today, wrong as a design rule. Someone will cite it later, so it is written
   down here that it does not decide the format.

   The device key is the DS peripheral with an RSA-3072 key in a protected eFuse
   block, and the algorithm id is `rsa-pss-sha256` (the only scheme the DS peripheral
   signs, `hb_crypto.c:12-19`). The NVS public key candidate is for a different job -
   verifying what the station or a vendor issues - and it cannot be the evidence key,
   because a public key attributes nothing.

   The cost, written down rather than around: **a stolen device is a signing oracle for
   as long as it is powered.** There is no cryptographic fix for that, only revocation
   that works. That is why section 5 is load-bearing rather than paperwork.

Until these exist, S4's checks run against fixtures and say so in the same words the
bundle reader uses for a bundle it built itself.

## 4. The provisioning record

One per unit, canonical JSON, signed by the station key, appended to the ledger as a
`provision` entry (a different kind from a `checkpoint` entry, so a ledger listing
cannot confuse a unit with a case).

    {"v":1,"kind":"qareen-provision",
     "serial":"QR-0A1B2C",
     "station_fingerprint":"<64 hex>",
     "device_pub":"<base64 DER, SubjectPublicKeyInfo>",
     "device_key_id":<u32>,
     "algorithm":"rsa-pss-sha256" | "ecdsa-p256-sha256",
     "issued_unix":<int>,
     "challenge":"<32 random bytes, base64>",
     "challenge_sig":"<base64>",
     "efuse_readback_sha256":"<64 hex>" | null}

The rules, each one because of a way this goes wrong:

- **The challenge comes from the station's RNG, not the device.** A device that
  supplies its own challenge proves it can sign a number it chose.
- **A record with no verified challenge signature is not written.** The station
  verifies the signature under `device_pub` before it writes anything. A claim is
  not a provisioning, and this is the check the design document's own step 4 calls
  "the difference between a claim and a proof".
- **`efuse_readback_sha256` is over the bytes the device reported back**, so a
  verifier can tell a record written after a readback from one written from
  intentions. When there is no readback, it is null and the record says so rather
  than carrying a plausible hash.
- **The same serial provisioned twice with different keys is a FAIL.** Either a
  cloner or a re-flash, and the station cannot tell which. It refuses to overwrite
  and names both keys.
- **The serial is stored as the device reported it.** The station does not normalise
  case, spacing or width: a label that differs is a different label, and quietly
  normalising one is how a binding ends up pointing at the wrong unit.

## 5. Revocation, as it actually is

**Who can revoke.** The station operator, holding the station key. Not the device,
not a URL, not the network, not a management token. There is no remote kill: the
design document says the same, and it is right, because a device that can be
disabled over the air is a device whose evidence can be disabled over the air.

**Where the list lives.** The station's ledger is the record of truth: an
append-only, hash-chained entry per revocation (`{"kind":"revoke","serial":...,
"at_unix":...,"reason":...}`), so a revocation cannot be quietly removed any more
than a case can. What a verifier gets is an exported revocation list: canonical
JSON, signed by the station key, carrying every revocation and the time the list was
made. The ledger is not handed out; the list is.

**How a verifier learns of it.** It must be given the list, or fetch one. There is
no push, and this is the part to say plainly rather than design around: an offline
verification of a package cannot learn of a revocation issued after that package was
made. A verifier holding only the package is checking the case as it stood when the
package was sealed. So:

- C19 with no list reports "not run: no revocation list in the input", never PASS.
  A pass would claim a currency the input cannot support.
- A list carries the time it was made. `--strict` refuses a list older than the age
  the operator set, because a stale list and no list are the same answer to the
  question "is this device still good".
- A fetch is a separate trust decision: the channel and the freshness are part of
  it, and the station reports which list it used and when it was made.

**What a case verifies as afterwards.** The case does not change. The records still
hash, the receipt still verifies, the package still opens. What changes is standing,
and the report names the boundary:

- records dated **after** the revocation: FAIL, by name, with the revocation time.
  That is the case the revocation exists for.
- records dated **before** the revocation: the case stays valid as a record of what
  happened then, and the report says the device was later revoked at this time.

Revocation must not retroactively disown a valid record, because then anyone could
disown evidence by revoking a device after the fact, and the records would be worth
exactly as much as the operator's convenience. This is the same asymmetry as FA-1:
the record of the past is not something the station gets to edit.

## 6. What S4 adds, in this order

1. `provision`: challenge, verify, write the record, refuse an unproven claim.
2. `device-cert`: the certificate a verifier holds, and the label-to-key binding.
3. `revoke` and `revocations export`: append to the ledger, export the signed list.
4. C13 real (label plus certificate plus binding, refusing a disagreement), C14/C15
   real (device key, chosen by algorithm id), C19 real (with a list, not run
   without one).

Each runs against fixtures first. A real device arrives when the firmware can produce
one, and the day it does, the refusal will name the byte and the field exactly as the
bundle reader does.

## 7. Open, and not mine to settle

1. Which device-key mechanism: DS blob or NVS public key. It decides whether a stolen
   device is a signing oracle, so it decides how much revocation has to carry.
2. Who signs the head: the station (tree, Q96) or the device (document, section 3).
   Not both. The answer changes C15's key, not its shape.
3. Whether the device can report its key id and protection bits. The design
   document's step 4 needs it and the tree does not do it.

## 8. The checkpoint file: QRCK version 1

The format is the firmware's. `components/qareen/src/core/hb_ckpt.h` defines it and
`hb_ckpt_parse` reads it, so the station writes that layout and nothing of its own.
Little endian:

    0   magic             4   "QRCK"
    4   version           1   1
    5   key id            4   the id of the key the station signed with
    9   algorithm         1   1 = RSA-3072 with SHA-256
    10  signature length  2   384 for algorithm 1
    12  head             32   SHA-256 of the chain head
    44  signature         n   the station's signature over bytes 0..43

The signature covers bytes 0 through 43 inclusive, which is everything before the
signature field.

**What went wrong before this.** The station wrote a layout of its own: a five-byte
magic `QRCK1`, a u32 algorithm, a u32 signature length, and a signature over the head
alone. Measured by the review, both directions: the device's parser called the
station's file version 49 - the ASCII `1` of `QRCK1` - and the station called the
device's file `b'QRCK\x01', not b'QRCK1'`. Every C14/C15 pass in the suite was over a
blob the station wrote for itself, which is the failure a suite with both ends in one
process cannot see.

**The test is the other end.** `tests/ckpt_xcheck.c` compiles the firmware's own
`hb_ckpt_parse` from `QAREEN_FW_SRC` and runs it over a checkpoint the station wrote,
and lays a blob out to `hb_ckpt.h` for the station to parse. The old layout is kept in
the suite as a fixture and asserted to come back `bad_version` with `version 49`.

**Who signs it.** The key that wrote the checkpoint, which for QRCK v1 is the
station's RSA-3072 checkpoint key, not the device's. C15 verifies under `--ckpt-pub`
and reports not run without it.

## 9. What S4 shipped

- `provision` (challenge, verify, write; a claim without a signature is refused and
  nothing is written), `device-cert`, `revoke`, `revocations export`,
  `device-keygen` (a fixture RSA-3072 key, labelled as one).
- C13 real: the label is evidence only when a certificate binds it to a key, and a
  certificate and a case that disagree fail with both values printed.
- C14 real: QRCK1 parses, and its head matches the chain state.
- C15 real: the signature verifies under the device key from the certificate, with
  the key id and algorithm checked against what the certificate says.
- C19 real: with a list, records dated at or after the revocation fail by name;
  records before it stay valid and the report says the device was revoked later.
  Without a list it reports not run, never PASS.

Everything above runs against fixtures. The fixture device key says it is a fixture
in its own output, and the day a real device produces a QRCK1 checkpoint, the
refusal will name the byte and the field the way the bundle reader does.
