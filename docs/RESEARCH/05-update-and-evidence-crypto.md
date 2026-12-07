# 5. Signed update and evidence chain: primitives, parameters, and what the silicon gives us

Design-grade answers for the two cryptographic chains Qareen needs: the chain that decides what code runs, and the chain that decides whether evidence is trustworthy. Every parameter is stated so an implementer can type it in, and every choice names the alternative that was rejected.

Inference is marked `[inferred]`. Facts that still need a bench or a doc check are marked `[verify]`.

---

## 5.1 The two chains are not the same problem

| | Update chain | Evidence chain |
| --- | --- | --- |
| What it protects | Which code the device will execute | Whether a record was altered after capture |
| Who attacks it | Remote attacker on the update path, a compromised build server, a user with a wrong file | Whoever holds the device or the SD card afterwards, including the operator |
| Failure mode if we get it wrong | Remote code execution, or a bricked device | Evidence that looks valid but is not, in a report someone else relies on |
| Time direction | Forward: only newer, authorised images | Append: only more records, never edits |
| Key lifetime | Long for the boot key, shorter for the release key | Per device, archived forever |
| Hardware root | eFuse digest, ROM bootloader | eFuse key, DS/HMAC peripheral |

Treating them as one problem produces the usual mistakes: a single signing key for both, a checksum used as authenticity, and evidence hashes stored next to the file they protect.

---

## 5.2 The update chain

### What the ROM and second-stage bootloader will actually verify

On the ESP32-S3, Secure Boot v2 verifies the second stage bootloader and each application image with **RSA-PSS**, using a **3072-bit** key, **SHA-256** as the hash, **MGF1** as the mask generation function, **salt length 32 bytes**, and the default trailer field `0xBC`. Each signature block carries the signature of the preceding image and the corresponding RSA-3072 public key; a digest of that public key is stored in eFuse. Three key digest slots exist (`SECURE_BOOT_DIGEST0..2`), each with a revocation bit, and there is an aggressive-revoke option that revokes a key as soon as verification with it fails. Unused slots should be revoked so an attacker cannot add a trusted key later. Source: [ESP-IDF Secure Boot v2, ESP32-S3](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/security/secure-boot-v2.html).

Two restrictions from the same page change our recovery design:

- Enabling Secure Boot or flash encryption **disables the USB-OTG stack in the ROM**, so updates over the serial emulation or DFU on that port stop working. Our recovery path cannot be "plug in USB and DFU" once security is on.
- After Secure Boot is enabled, **further eFuse read-protection is not possible by default** (there is a config to allow it, with its own warning). Keys that must be read-protected have to be burned and protected *before* Secure Boot is enabled.

`[inferred]` The Kconfig exposes an app signing scheme with RSA as the documented default. We should not assume an ECDSA boot chain is available on the IDF version we ship until someone checks the Kconfig for the exact target and records the answer here. The rest of this section assumes RSA-3072 for the boot chain, because that is what the documentation describes.

### Layer 1: the boot key

- **Primitive**: RSA-PSS, 3072-bit, SHA-256, MGF1, salt 32.
- **Where the private key lives**: offline, on a machine that is not connected to the build server. Two people hold it (see `04-lessons.md` L42).
- **Where the public half lives**: eFuse digest in slot 0. Slots 1 and 2 are revoked until we need a rotation.
- **Rotation**: burn the new digest into a free slot, ship an image signed with the new key, then revoke the old slot in a later release. This is a one-way ratchet with at most three steps, so it is for emergencies, not routine hygiene.
- **Rejected**: a single key shared with the release signing key. A leaked build server must not be able to sign a bootloader.
- **Rejected**: ECDSA for the boot chain, until we confirm support on our target; smaller keys are nice but not at the cost of an unsupported path.

### Layer 2: the update manifest

The manifest is what the running firmware checks before it accepts an image, and it carries the policy the bootloader cannot know.

```
manifest = {
  "format": 1,
  "product": "honey-badger",
  "hw_target": "<board id>:<rev>:<flash MB>:<psram MB>",
  "image": { "offset": ..., "length": ..., "sha256": "<32 bytes>" },
  "version": "1.4.2",
  "build_id": "<git sha>",
  "created": "<RFC3339 UTC>",
  "min_secure_version": 3,
  "rollback_counter": 41,
  "min_bootloader": 2,
  "notes_url": "...",
  "key_id": "release-2026-a"
}
signature = ECDSA-P256-SHA256(canonical_bytes(manifest), release_key)
```

Rules that matter, each one from a documented attack class in TUF:

- **`hw_target` is checked before any write.** Marauder's brick came from writing a binary for a different board ([#1294](https://github.com/justcallmekoko/ESP32Marauder/issues/1294)).
- **`min_secure_version` and `rollback_counter` are compared against eFuse state, not against the running image's own claim.** This is the anti-rollback rule; see 5.4.
- **Canonical encoding is specified once.** Deterministic CBOR or a documented JSON canonical form, with the exact byte sequence signed. Never "the JSON as serialised by whatever library is on the build host".
- **`key_id` is a pointer, not a trust decision.** The verifier looks up the key in its own list; the manifest cannot introduce a new key.

`[inferred]` ECDSA P-256 for the manifest, because mbedTLS ECDSA verification is a well-trodden path in ESP-IDF, the signature is small (64 bytes raw), and we do not need the bootloader to verify it. If we later want the ROM chain to cover the manifest too, it moves to RSA-3072.

**Rejected**: Ed25519 for the ESP32-side verification. It is the better primitive, and we will use it on the Pi side where libsodium is available, but `[verify]` mbedTLS EdDSA support must be confirmed for the exact IDF version and configuration before we depend on it on the MCU.

### Layer 3: the transport and the server

- The device fetches the manifest over TLS with certificate pinning to our own CA, but **TLS is not the trust anchor**. The signature is. A compromised CDN must not be able to serve code.
- The server can return a **deny rule** ("do not install anything below 1.4.2, or anything with `key_id` X") signed with the timestamp key, which is what gives us a kill switch without shipping a fix. This is TUF's timestamp/snapshot split, scaled down ([TUF spec](https://theupdateframework.github.io/specification/latest/)).
- Offline updates (SD card) are allowed, and they go through exactly the same manifest check. There is no "trusted file on the SD card" path. This is the specific mistake in Marauder.

### 5.3 What happens when a device cannot reach the server

- Update checks are best-effort and never block boot.
- A device with no network can still install from SD, because the manifest is signed.
- Anti-rollback state is local, so a device that has been offline for a year still refuses an old image.

---

## 5.4 Anti-rollback: the constraint most teams miss

ESP-IDF's anti-rollback compares the application's `secure_version` against a value in eFuse and refuses to boot an app with a lower value ([OTA docs, anti-rollback](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/system/ota.html)). Two numbers from that page decide our whole versioning policy:

- The `secure_version` field is **16 bits at maximum**, which the documentation states means **only 16 anti-rollback steps** over the life of the device.
- The field can be made shorter, which reduces the number of steps further.

So anti-rollback is a scarce resource. The policy:

- `secure_version` increments **only when a release fixes a security issue that makes older images dangerous**, not on every release. A normal feature release leaves it alone.
- We reserve a documented ladder now (for example 1 = first production, 2..16 held for security fixes) and record it in `DECISIONS.md`, because the device cannot get those steps back.
- The ordinary "I want the previous version back" case is handled by **A/B rollback**, not by anti-rollback. Those are different mechanisms: `CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE` plus `esp_ota_mark_app_valid_cancel_rollback()` gives us "this new image failed its health check, boot the other slot", which is free and unlimited. Anti-rollback is the thing that stops an attacker downgrading to a known-vulnerable build.

App rollback mechanics, from the same page: a new image boots once in `ESP_OTA_IMG_NEW`, becomes `PENDING_VERIFY`, and if the app does not confirm within the boot (by calling `esp_ota_mark_app_valid_cancel_rollback()`), the next reset rolls back. `[inferred]` Our health check should be: display initialised, storage mounted, each claimed radio initialised, self-test record written. Anything else rolls back.

---

## 5.5 Flash encryption, and the PSRAM detail

Flash encryption on the ESP32-S3 is XTS-AES: either **AES-128 with a 256-bit key** (`XTS_AES_128_KEY`, one 256-bit eFuse block) or **AES-256 with a 512-bit key** split across two blocks (`XTS_AES_256_KEY_1` and `_2`). The key is generated on first boot or pre-burned, and it must be read-protected ([flash encryption doc](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/security/flash-encryption.html)).

- We use **XTS_AES_256** (512-bit key material). The cost is one more eFuse block and a small throughput hit; the benefit is margin against future cryptanalysis and a comfortable key size for a device with a ten-year life.
- If external PSRAM is fitted, the cache decrypts it transparently when flash encryption is on, so PSRAM contents are encrypted at rest too. That is worth stating in the threat model: it protects a chip-off read of the PSRAM, not a live attack.
- **Order matters**: flash encryption first, then Secure Boot v2. A maintainer answer on the tracker confirms flash encryption cannot be enabled after Secure Boot v2 ([esp-idf #16084](https://github.com/espressif/esp-idf/issues/16084)), and Espressif's workflow page gives the required sequence ([enablement workflows](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/security/security-features-enablement-workflows.html)).

---

## 5.6 What the ESP32-S3 hardware gives us, honestly

| Feature | What it does | What it does not do | Our use |
| --- | --- | --- | --- |
| Secure Boot v2 | RSA-PSS chain from ROM to app, verified at boot and at OTA | Does not survive fault injection (see below), does not cover data partitions unless we sign them | Boot chain; app images; signed data partitions |
| Flash encryption | XTS-AES at rest, transparent through the cache, includes PSRAM | Does not protect a running device, key recovery by side channel is demonstrated | Everything on flash; the case database |
| HMAC peripheral | HMAC-SHA256 with the key in eFuse, software can use it but not read it; key purposes for DS, JTAG enable, or both | Not a general purpose crypto engine; purpose is fixed at burn time | Root for DS key protection; key derivation for evidence keys |
| DS peripheral | RSA signatures with the private key never readable by software | `[verify]` key size is fixed by the peripheral (RSA-3072 per the IDF documentation); one key per purpose; not a general secure element | Device identity, evidence signing |
| Anti-rollback | eFuse `secure_version` gate in the bootloader | Only 16 steps ever; 16-bit field | Security-fix ladder only |
| App rollback | Two-slot rollback on failed health check | Not protection against a malicious but validly signed image | Every OTA |
| JTAG | Disabled when security features are on; can be soft-disabled and re-enabled with an HMAC key | `[inferred]` A lab with the right key can re-enable it; the fuse plan must account for it | Off in production, documented lab path |
| eFuse in general | One-way bits for keys, digests, revocation, secure version | Cannot be undone, cannot be read-protected after Secure Boot by default | The whole trust root, burned in a fixed order |

What the silicon does **not** give us, and therefore what we must not claim:

- No process isolation on the MCU. An app and the kernel share an address space, so "permission" is a convention enforced by our code, not by hardware. The permission model lives on the Pi side where there is an MMU, or it does not exist.
- No attestation service. The device can prove it holds a key; it cannot prove what software it is running to a remote party without a chain we build.
- No protection against a determined physical attacker. See the next section.

---

## 5.7 Documented fault-injection weaknesses, and the mitigations that exist

| Attack | What it defeats | Source | Mitigation we can apply |
| --- | --- | --- | --- |
| Fault injection against eFuse protections (CVE-2019-17391) | eFuse read protection | [Espressif advisory](https://www.espressif.com/en/news/Security_Advisory_Concerning_Fault_Injection_and_eFuse_Protections) | Use a chip revision with the ROM countermeasures; treat eFuse protection as cost, not proof |
| Voltage/clock faulting plus warm-reset SRAM retention, flipping the `DISABLE_DL_DECRYPT` OTP bit; the ROM UART downloader cannot be disabled on that generation | Secure boot and flash encryption | [Habr walkthrough of CVE-2020-13629](https://habr.com/ru/companies/ruvds/articles/522080/) | Latest revision; disable UART download mode in eFuse where the silicon allows; physical access control |
| EMFI to jump into ROM UART download mode with Secure Boot v2 and flash encryption in release mode, UART download "permanently disabled" (CVE-2023-35818) | Secure boot, flash encryption | [AR2023-005](https://documentation.espressif.com/AR2023-005%20Security%20Advisory%20Concerning%20Bypassing%20Secure%20Boot%20and%20Flash%20Encryption%20Using%20EMFI%20EN.html) | Chip revision choice; tamper-evident enclosure; assume extraction is possible and make keys per-device and revocable |
| Correlation power analysis plus fault injection on ESP32-C3/C6 (AR2023-007) | Secure boot and flash encryption | [AR2023-007 (CN)](https://documentation.espressif.com/AR2023-007%20%E5%85%B3%E4%BA%8E%E4%BD%BF%E7%94%A8%20CPA%20%E5%92%8C%20FI%20%E6%94%BB%E5%87%BB%E7%BB%95%E8%BF%87%20ESP32-C3%20%E5%92%8C%20ESP32-C6%20%E5%AE%89%E5%85%A8%E5%90%AF%E5%8A%A8%E5%8F%8A%20flash%20%E5%8A%A0%E5%AF%86%E7%9A%84%E5%AE%89%E5%85%A8%E5%85%AC%E5%91%8A%20CN.html) | Do not build the threat model on "the C6 is newer so it is safer"; check advisories per part |
| Power side-channel recovery of the flash encryption key | Flash encryption | [Courk](https://courk.cc/breaking-flash-encryption-of-espressif-parts) | No software fix. Physical countermeasures only |

The honest summary, and the sentence that should appear in our threat model document: **on this class of silicon, an attacker with the device and lab equipment can eventually read the flash and the keys. Our security properties therefore rest on per-device keys that can be revoked, on secrets that never live only on the device, and on signatures that a captured device cannot forge.**

Mitigations that are worth the money, in order:

1. Per-device keys and server-side revocation (defeats mass exploitation of one extracted key).
2. No long-lived server credential on the device; short-lived tokens bound to the device key.
3. Physical: tamper-evident seals, potting or conformal coating over the flash and SoC, and a documented response when a seal is broken.
4. Chip revision choice, checked against the advisory list at purchase time, not at design time.
5. Burn order discipline, so the device never ends up in the state where keys cannot be protected.

---

## 5.8 The evidence chain

### Goal and threat model

The claim we need to support is narrow and strong: **this artifact was captured by this device, at this time, and has not been altered since.** We do not need to prove the artifact is true, only that it is unmodified and attributable.

The attacker is whoever holds the device or the card later, including the operator. That is why a hash stored in the same directory as the file is useless: whoever can edit the file can edit the hash.

### Primitives and parameters

- **Artifact hash**: SHA-256 over the exact bytes written, computed as the bytes stream to storage (not by re-reading the file afterwards).
- **Record**: canonical CBOR with fields `case_id`, `seq` (monotonic), `artifact_path`, `sha256`, `size`, `captured_utc`, `monotonic_ticks`, `boot_id`, `time_source`, `source_app`, `hardware` (module ids, antenna profile, calibration id), `operator_note_hash`.
- **Chain**: `h_0 = SHA-256(case_id || device_pubkey)`; `h_i = SHA-256(h_{i-1} || canonical(record_i))`. The chain head is what gets signed.
- **Signature**: ECDSA P-256 over `h_n` at case close, by the device key in the DS peripheral. On the Pi side, Ed25519 with libsodium over the same head, so a case that spans both devices has two signatures.
- **Export**: artifacts, records, the chain head, the device public key, the firmware version and hash, and a one-page method statement. Verification is a 30-line script we ship.

`[inferred]` A hash chain, not a Merkle tree, for the device. A tree is worth it when a third party needs an inclusion proof for one artifact out of millions (that is why Certificate Transparency uses one, [RFC 6962](https://www.rfc-editor.org/rfc/rfc6962)). Our cases are hundreds of artifacts, and a chain is simpler to verify by hand, which matters more.

**Rejected**: HMAC over the records with a device secret. It proves the device made the record but cannot be checked by anyone who does not hold the secret, which defeats the purpose of handing evidence to someone else. Signatures, not MACs, for anything that leaves the device.

**Rejected**: storing the hash inside the artifact's filename or a sidecar file. Both are editable together.

**Rejected**: filesystem timestamps as the time record. Flipper's FAT layer writes whole seconds into a 2-second field ([#4543](https://github.com/flipperdevices/flipperzero-firmware/issues/4543)), and its RTC loses up to a second per boot ([#4544](https://github.com/flipperdevices/flipperzero-firmware/issues/4544)). Our `time_source` field exists so a reviewer can see whether a timestamp came from a disciplined RTC, GPS, NTP, or was never set.

### Where the keys come from

- The **device signing key** is the DS key, burned at provisioning, never readable.
- The **case encryption key** (if the user enables case encryption) is derived: `HKDF-SHA256(ikm = HMAC(device_root, "case-kdf"), salt = case_id, info = "hb-case-v1")`. The device root is an HMAC-purpose key in eFuse.
- The **PIN** never encrypts evidence directly. It unwraps a key-encryption key, so a PIN change does not require re-encrypting a case.

### Verification recipe (what a third party does)

1. Recompute `h_i` for each record in order and compare to the signed head.
2. Recompute SHA-256 of each artifact and compare to its record.
3. Verify the head signature against the device public key, and verify that the public key fingerprint matches the one in the device certificate chain we published.
4. Read the method statement for what was and was not observed.

If step 1 or 2 fails, the export is not evidence. If step 3 fails, it is not ours. If step 4 is missing, the evidence is incomplete even when the hashes check out.

---

## 5.9 Rejected alternatives, in one table

| Alternative | Why it was rejected |
| --- | --- |
| CRC32 as the update check | Integrity only. Flipper's updater documents CRC32 for the `.dfu` ([OTA docs](https://developer.flipper.net/flipperzero/doxygen/ota_updates.html)); a crafted image passes a checksum |
| One global signing key for boot, updates, and evidence | A single leak compromises everything; TUF's role split exists to avoid exactly this |
| Ed25519 for boot verification | The ROM chain is RSA-PSS; unsupported primitive in the trust anchor |
| AES-CBC plus a separate HMAC | Composition risk and easy to get wrong; AEAD is one decision, not two |
| ECB anywhere | Leaks structure; no use case justifies it |
| Counter nonces without atomic persistence | KRACK is the canonical example of what happens when a nonce counter restarts ([krackattacks.com](https://www.krackattacks.com/)) |
| Random 96-bit GCM nonces at volume | Birthday-bound risk with many messages under one key; use a 32-bit random prefix plus a 64-bit counter, or XChaCha20-Poly1305 with 192-bit random nonces |
| Keys in NVS or a config file | Readable by anything with flash access; NVS is not a keystore |
| MAC instead of signature on evidence | Cannot be verified by a third party |
| Timestamps from the filesystem | Demonstrably wrong on this hardware class |
| "Secure boot is on, therefore keys are safe" | Contradicted by four documented physical attacks above |

---

## 5.10 Open items to close before implementation

1. `[verify]` Whether the IDF version we ship exposes ECDSA for Secure Boot v2 on ESP32-S3, and what the Kconfig symbol is.
2. `[verify]` DS peripheral key size and slot count for our exact part, from the Technical Reference Manual, not from a blog.
3. `[verify]` mbedTLS EdDSA availability, if we want Ed25519 on the MCU rather than only on the Pi.
4. `[inferred]` XTS_AES_256 throughput cost on our flash part; measure before committing, because capture paths write a lot.
5. `[inferred]` The 16-step anti-rollback ladder: agree the numbers with the team and write them into `DECISIONS.md` before the first production burn.
