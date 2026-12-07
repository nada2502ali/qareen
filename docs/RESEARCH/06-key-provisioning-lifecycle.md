# 6. Key provisioning: the full lifecycle for one key per device

This is the runbook. It covers what gets generated where, the order the fuses get burned, what the provisioning database holds, every failure mode we could think of, and what an attacker with the device in hand can and cannot do at each stage.

The fuse order and the "cannot undo" properties come from Espressif's documentation (`05-update-and-evidence-crypto.md` section 5.6 has the sources). The rest is design, marked `[inferred]` where it is our choice rather than a documented fact.

---

## 6.1 Key inventory

| Key | Algorithm / size | Generated where | Stored where | Readable by software | Lifetime | Rotation | Revocation |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Secure Boot signing key | RSA-3072, PSS | Offline HSM or air-gapped machine | Offline, two custodians | No | 5+ years | New digest in slot 1 or 2, then revoke old | eFuse revoke bit, one-way |
| Release manifest key | ECDSA P-256 | Build infrastructure, wrapped by the offline key | CI secret store, HSM-backed | On build host only | 12 months | New `key_id` in the manifest | Remove from device key list, signed deny rule |
| Device identity key | RSA-3072 (DS peripheral) | On the device at provisioning, exported only as ciphertext | eFuse key block, encrypted by the HMAC key | No | Device life | Not rotatable in place; re-provision or replace | Server deny list by public key fingerprint |
| Device HMAC root | 256-bit or 512-bit HMAC key | On the device | eFuse, read-protected, purpose 5 or 7 | No (usable, not readable) | Device life | Not rotatable | Same as device identity |
| Flash encryption key | XTS-AES-256 (512 bits) | On the device at first boot, or pre-burned | eFuse, read-protected, two blocks | No | Device life | Not rotatable; reflash requires the key | Device retirement |
| Case key-encryption key | 256-bit, derived | Derived at unlock | RAM only | Yes, while unlocked | Session | Derived per unlock | PIN change re-wraps, no data re-encryption |
| Per-case content key | 256-bit, derived | Derived per case | Wrapped in the case header | Yes, after unwrap | Case life | Re-wrap on PIN change | Case deletion |
| Server session token | Short-lived JWT | Server | RAM, never flash | Yes, in memory | Minutes to hours | Automatic | Server-side |
| Provisioning station credential | mTLS client cert | Factory PKI | Station keystore | Station only | 12 months | Re-issue | PKI revocation |

Rules that fall out of this table:

- **No secret is shared between devices.** Not the flash key, not the identity key, not a "fleet HMAC". A single extracted key must cost exactly one device.
- **No long-lived server credential on the device.** The device authenticates with its identity key and gets a short token. This is what makes revocation meaningful.
- **The device private keys never exist in a readable form**, which is the whole point of the DS and HMAC peripherals ([DS](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/peripherals/ds.html), [HMAC](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/peripherals/hmac.html)).

---

## 6.2 Provisioning sequence

The order below is dictated by two documented constraints: keys that must be read-protected have to be burned **before** Secure Boot is enabled, and flash encryption cannot be enabled after Secure Boot v2 ([esp-idf #16084](https://github.com/espressif/esp-idf/issues/16084)).

**Stage 0, identity of the unit.** Read the chip's unique MAC and the board's revision strap. Assign a serial. Refuse to provision a board whose revision is not in the supported table, because a fuse burned on an unsupported board is a wasted board.

**Stage 1, HMAC root.** Generate a random HMAC key on the station (never on a host that logs it), burn it into a key block with purpose `HMAC_UP` (purpose 5 or 7, depending on whether the same key also enables JTAG). Immediately apply read protection. Verify by using the key: the HMAC peripheral returns a digest for a known input, and it matches the station's computation.

**Stage 2, device identity key.** Generate an RSA-3072 key pair. Keep the private key only long enough to encrypt it with the HMAC key (this is the DS provisioning flow), burn the ciphertext into the DS key block, and destroy the plaintext. Record the public key and its SHA-256 fingerprint. `[inferred]` The exact station tooling is the IDF `esp_secure_cert` flow; the point that matters for the design is that the plaintext private key exists only inside the station's memory.

**Stage 3, flash encryption key.** Either let the device generate it on first boot (simplest, and it is read-protected automatically when flash encryption is enabled during the Secure Boot step) or pre-burn it. Our choice: let the device generate it, because it never has to leave the chip, and the station never holds a copy. Record that the device did so, and the boot where it happened.

**Stage 4, Secure Boot.** Burn the digest of the Secure Boot public key into `SECURE_BOOT_DIGEST0`, set the key purpose, and **revoke the two unused slots** so no future key can be added. Then enable Secure Boot in release mode, which also locks further eFuse read-protection by default.

**Stage 5, close the doors.** Burn the UART download disable and JTAG disable fuses. Verify that the ROM downloader refuses a connection and that JTAG does not enumerate.

**Stage 6, secure version baseline.** Set `secure_version` to the first rung of the ladder (see 5.4). This is the last fuse write in the normal flow.

**Stage 7, record.** Write the provisioning record (6.3) to the database **before** the unit leaves the station, and print a label with the serial and the public key fingerprint. The label is what lets a human match a physical device to a database row.

**Stage 8, self-test.** Boot the provisioned firmware, run the hardware self-test, produce a signed attestation blob (device key over the self-test result, the firmware hash, and the serial), and store it. A unit that fails the self-test after fusing is scrapped, not reworked.

`[inferred]` Stages 1 to 6 should be one automated station script with a hard gate between stages, because the most expensive failure here is a human doing step 4 before step 2.

---

## 6.3 What the provisioning database holds

No secrets. Ever. If the database leaks, nothing decrypts.

```
device(
  serial, board_id, hw_rev, chip_rev, flash_mb, psram_mb,
  mac_wifi, mac_bt,
  device_pubkey_pem, device_pubkey_sha256,
  sb_key_id, sb_digest_sha256,
  fe_enabled, fe_key_blocks,          -- block numbers only, never key material
  secure_version_baseline,
  provisioned_at, station_id, operator_id,
  attestation_blob, attestation_verified_at,
  state,                              -- see 6.6
  notes
)
```

Two properties worth designing for: the record is written **once** and only appended to (state changes are rows in an audit table), and the fingerprint is what every later check keys on, so a typo in the serial cannot silently map to the wrong key.

---

## 6.4 Failure modes and the runbook for each

| Failure | What actually happened | What to do | How to prevent it |
| --- | --- | --- | --- |
| Fuses burned, database write failed | The device is provisioned but unknown | Re-scan the device: read the public key fingerprint from the attestation blob over the provisioning serial port, and insert the row manually with a flag | Write the row before the last fuse, and re-read the device to confirm the row matches |
| Station loses power mid-burn | Some fuses are set, others are not; eFuse writes are per-bit and monotonic | The station resumes from the last completed stage; a "partially provisioned" state exists and is not shippable | Checkpoint after every stage, and make each stage idempotent |
| Flash encryption enabled after Secure Boot | Impossible; the sequence is enforced by the silicon | The unit is a development unit forever; label it and keep it in the lab | Station script enforces the order and refuses to continue |
| Keys burned without read protection, then Secure Boot enabled | Read protection can no longer be applied by default | Scrap the unit, or accept it as a lab unit | Read-protect in the same stage as the burn, before Secure Boot |
| Wrong board revision provisioned | Fuses spent on a board we cannot support | Keep it as a lab board | Revision check in stage 0 against the supported table |
| Duplicate serial assigned | Two devices with one identity in the database | Both are quarantined until physically identified by MAC | Serial derived from MAC plus a station-side uniqueness check |
| Provisioning key (station mTLS) expired | Station cannot record anything | Station refuses to start provisioning; queue nothing | Certificate expiry alarm 30 days ahead |
| Server unreachable during provisioning | Device cannot fetch its first config | Provision offline: the attestation blob is stored on the station and uploaded later, signed | Treat the network as optional at the station |
| Device identity key lost or corrupted | Signatures fail; the device cannot authenticate | Re-provision is impossible in place (the DS block is one-way); issue a replacement device and revoke the old identity | Self-test at stage 8 that signs and verifies a test blob |
| Two people burn the same board | The second burn fails on the digest slot | The station detects the existing digest and stops | One station, one serial, one lock file |

---

## 6.5 What an attacker with the device in hand can do

This is the table that should be in the threat model document, because it is the one people get wrong.

| Attacker capability | Before provisioning | After provisioning, PIN set | After provisioning, no PIN | With lab equipment (EMFI, CPA) |
| --- | --- | --- | --- | --- |
| Read flash contents | Yes | Only ciphertext (XTS-AES-256) | Only ciphertext | Yes, key recovery is documented (Courk) |
| Replace firmware | Yes | Only with a signed image | Only with a signed image | Can bypass Secure Boot (CVE-2023-35818, CVE-2020-13629) |
| Read the device private key | n/a | No (DS peripheral) | No | Possibly, with effort, and only that device's key |
| Forge evidence signatures | Yes | No | No | Only for that device, and only until revoked |
| Impersonate the device to the server | Yes | No, without the key | No | Only for that device, and only until revoked |
| Read case data | Yes | No, without the PIN (keys derived from it) | Yes, the case key is available to the device | Yes |
| Re-provision a fresh identity | Yes | No, fuses are spent | No | No, the digest slots are revoked |
| Undo a revocation | n/a | No | No | No |

Two consequences to design for:

1. **The PIN is the only thing standing between a stolen device and its case data.** So the PIN path needs: a KDF with a device-bound salt, an attempt counter that survives reflash, an idle autolock, and a documented recovery that wipes rather than reveals. A PIN that protects a screen and not the storage is the Momentum failure mode ([#599](https://github.com/Next-Flip/Momentum-Firmware/issues/599)).
2. **Revocation is the only durable answer to extraction.** Design the server so a device can be cut off in one step, and so that evidence already signed stays verifiable afterwards (the public key is archived, not deleted).

---

## 6.6 Device identity state machine

```
manufactured -> provisioned -> active -> suspended -> revoked -> retired
                     |            |          |
                     |            +-> (PIN lockout, no server contact)
                     +-> (self-test failed: scrapped)
```

- **provisioned**: keys exist, attestation verified, nothing shipped yet.
- **active**: server has seen a valid attestation within the policy window.
- **suspended**: billing, legal hold, or a support case. The device still boots and works offline; it cannot fetch updates or sync.
- **revoked**: deny list entry. The device refuses to sync, refuses new updates, and shows a clear screen saying so. It does not self-destruct, because destroying evidence on a revoked device is worse than the revocation.
- **retired**: end of life; keys archived, device wiped with a documented procedure.

`[inferred]` Suspension and revocation must be visible on the device screen. A device that silently stops syncing generates support tickets and, worse, an operator who does not know their evidence is not leaving the device.

---

## 6.7 Revocation design

- **Deny list, signed.** A signed list of revoked device key fingerprints with an issue time and an expiry, fetched with the update check. Devices cache it and enforce it offline until expiry.
- **Grace for offline devices.** A device that has not seen a fresh list for N days keeps working but marks new evidence as "not synced, list stale" so nobody mistakes it for current.
- **What revocation does not do**: it does not invalidate evidence signed before revocation, and it should not. It also does not recover data from a stolen device. Say both in the docs.
- **Key compromise response**: publish the deny list entry, publish an advisory naming the fingerprint (not the serial), and, if the compromise is a signing key rather than a device key, follow the manifest key rotation in `05-...` and the Secure Boot slot ladder.

---

## 6.8 What we deliberately do not do

- **No fleet master key** in firmware, for anything.
- **No key escrow** of device private keys on the server. If we hold them, they are not device keys; they are a liability.
- **No "factory reset restores trust".** A reset wipes data; it cannot un-revoke an identity, and it must not appear to.
- **No recovery of case data by support.** If the user loses the PIN, the data is gone. That sentence belongs in the UI, before they set a PIN, not in a knowledge base article.
- **No provisioning over the network.** The station is the only place a fuse gets burned.

---

## 6.9 Test plan for provisioning

1. **Twenty units through the full station flow**, with the database audited afterwards: every serial present, every fingerprint matching a device read-back.
2. **Power-cut injection at every stage boundary**, ten times each. Verify the resume path and that no unit leaves in an unshippable state without being marked.
3. **Order-violation tests**: try to enable flash encryption after Secure Boot, try to enable Secure Boot twice, try to burn a key into a revoked slot. Each must fail with a clear station error.
4. **Read-back audit**: for every unit, confirm UART download refuses, JTAG does not enumerate, flash reads back as ciphertext, and the attestation verifies against the recorded public key.
5. **Revocation drill**: revoke a test device, confirm it stops syncing within the policy window, confirm it still boots, confirm its previously signed evidence still verifies.
6. **PIN drill**: wrong PIN 100 times, verify the lockout escalates and survives a reflash attempt, and that the data is not recoverable by any documented procedure.
