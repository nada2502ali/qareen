# 1. Security and defence foundations

What actually applies to a handheld, battery-powered, multi-radio security device: the standards worth adopting, what they require in concrete terms, and the mistakes that keep recurring in this exact class of product.

Read this as the "why" behind `04-lessons.md`. Section references like (spec 9.2) point at the v1.0 specification's numbering.

---

## 1.1 The threat model we are actually building against

Most cyberdeck projects never write this down, and it shows in their bug trackers. Five attacker classes matter for us. They are different in what they can reach and what a compromise costs.

**A. Someone holding the device.** Lost, stolen, or borrowed. They have the flash, the SD card, the USB port, and unlimited time. This is the class that breaks every "we encrypt it with a key stored on the device" argument, because on a microcontroller the key is inside the thing they are holding.

**B. The radio neighbourhood.** A malicious NFC tag, a hostile access point, a malformed BLE advertisement, a Sub-GHz transmitter that is not a garage door. This is the class that turns a parser bug into a crash or a code execution. The Flipper tracker shows this class is real: a malicious Type 4 tag with a 16-bit length field is enough to overflow the NFC worker thread's stack ([flipperzero-firmware #4485](https://github.com/flipperdevices/flipperzero-firmware/issues/4485)).

**C. The supply chain of code we run.** Firmware updates, plugins, apps, SD-card payloads, and other people's `.bin` files. Marauder's SD-card update path writes an arbitrary binary to flash with no hardware check, which is how users turn a working device into a black screen ([ESP32Marauder #1294](https://github.com/justcallmekoko/ESP32Marauder/issues/1294)).

**D. The operator.** Our own user, acting outside the authorised scope, or simply making a mistake in a live environment. Section 11 of the spec claims scope enforcement; the terminal in section 7 quietly cancels it.

**E. Everyone else in the room.** Emissions, jamming, interference, and legal exposure. A device that transmits is a regulatory object before it is a security object.

NIST's data-centric threat modelling guidance (SP 800-154, initial public draft) is the right shape for this: start from the data and the flows, not from a diagram of boxes, then ask who can reach each flow. It is a draft, so treat it as method rather than as a compliance target ([csrc.nist.gov/pubs/sp/800/154/ipd](https://csrc.nist.gov/pubs/sp/800/154/ipd)).

The other framing worth adopting is the classic one: Saltzer and Schroeder's eight design principles, still the cheapest checklist in security. Least privilege, fail-safe defaults, complete mediation, separation of privilege, least common mechanism, psychological acceptability. Every failure in section 2 of this dossier is one of those principles being skipped ([web.mit.edu/Saltzer/www/publications/protection](https://web.mit.edu/Saltzer/www/publications/protection/)).

---

## 1.2 Standards that actually apply

| Standard / framework | What it gives us | Where it lands |
| --- | --- | --- |
| **NIST SP 800-193, Platform Firmware Resiliency** | The protect / detect / recover triad for firmware, and the idea that recovery must be automatic and rooted in hardware, not in the same image that just failed. | Secure boot design, A/B partitions, recovery mode. [csrc.nist.gov/pubs/sp/800/193/final](https://csrc.nist.gov/pubs/sp/800/193/final) |
| **NIST SP 800-154 (draft), data-centric threat modelling** | A method for enumerating data, flows, and attackers before writing code. | The threat model above, and the per-app permission matrix. |
| **The Update Framework (TUF) spec** | Concrete defence against rollback, freeze, mix-and-match, and key-compromise attacks on an update system, using separate root/targets/snapshot/timestamp roles. | OTA manifest design. [theupdateframework.github.io/specification/latest](https://theupdateframework.github.io/specification/latest/) |
| **Uptane** | TUF adapted for a fleet where one server compromise must not be fatal: director and image repositories with separate keys. | Our update server and signing-key split. [uptane.org](https://uptane.org/) |
| **RFC 9019 + RFC 9124 (SUIT)** | Firmware update architecture and manifest model for constrained devices: what a manifest must carry, how to express dependencies and preconditions. | Manifest fields for the ESP32 side. [rfc-editor.org/info/rfc9019](https://www.rfc-editor.org/info/rfc9019/), [rfc-editor.org/rfc/rfc9124](https://www.rfc-editor.org/rfc/rfc9124.html) |
| **Android Verified Boot (AVB)** | A worked example of a verified boot chain with a rollback index stored outside the image, and what "verified" means when the attacker has the flash chip. | Rollback counter design, boot state reporting. [source.android.com/docs/security/features/verifiedboot/avb](https://source.android.com/docs/security/features/verifiedboot/avb) |
| **Android permission model** | Install-time vs runtime permissions, signature-level permissions, per-app data directories, and the lesson that a permission the user cannot understand is a permission they will grant. | App manifest and permission UI. [developer.android.com/guide/topics/permissions/overview](https://developer.android.com/guide/topics/permissions/overview) |
| **Landlock LSM** | Unprivileged, stackable filesystem and network access control on Linux, usable by an application on itself without root. | Plugin sandboxing on the Pi side. [docs.kernel.org/userspace-api/landlock.html](https://docs.kernel.org/userspace-api/landlock.html) |
| **Linux capabilities(7)** | Why "run as root" is the wrong binary choice, and which capability each hardware action actually needs. | Service split on the Pi. [man7.org/linux/man-pages/man7/capabilities.7.html](https://man7.org/linux/man-pages/man7/capabilities.7.html) |
| **NIST SP 800-86 + RFC 3227 + ISO/IEC 27037** | Evidence handling: identify, collect, preserve, hash, record times, keep a chain of custody, never analyse the original in place. | Case and evidence manager (spec 9.2). [csrc.nist.gov/pubs/sp/800/86/final](https://csrc.nist.gov/pubs/sp/800/86/final), [rfc-editor.org/rfc/rfc3227](https://www.rfc-editor.org/rfc/rfc3227), [iso.org/standard/44381.html](https://www.iso.org/standard/44381.html) |
| **RFC 6962 (Certificate Transparency)** | The append-only Merkle log pattern, which is exactly what an evidence ledger wants: cheap proofs that a record existed and was not edited later. | Evidence hash chain. [rfc-editor.org/rfc/rfc6962](https://www.rfc-editor.org/rfc/rfc6962) |
| **PSA Certified (Arm)** | A vocabulary for silicon-level security claims (isolation, secure storage, attestation) and levels of assurance, useful when we choose parts. | Choosing between ESP32-S3, P4, and an external secure element. [psacertified.org](https://www.psacertified.org/getting-certified/silicon-vendor/overview/level-3/) |

Books worth the reading time, in the order that pays off for this project: Ross Anderson, *Security Engineering* (free online, 3rd edition), for the systems view and the case studies on hardware and payment systems ([cl.cam.ac.uk/~rja14/book.html](https://www.cl.cam.ac.uk/~rja14/book.html)); the *Hardware Hacking Handbook* for the physical-attack chapters that explain why eFuse readout protection is a speed bump, not a wall; Aumasson's *Serious Cryptography* for the primitives. We are not a cryptography project, and the fastest way to become a broken one is to invent crypto.

---

## 1.3 Key storage: what the ESP32-S3 actually gives us, and what it does not

Espressif's own security overview is the source for the following, and it is short enough to read in full ([docs.espressif.com, ESP32-S3 security](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/security/security.html)).

- **Secure Boot v2** builds a chain of trust over every mutable software entity, verified at boot and again on OTA.
- **Flash Encryption** encrypts off-chip flash, and on the S3 also encrypts what goes through the cache to external PSRAM.
- **A unique flash encryption key per device is the recommendation, not an option.** A shared key means one extracted key opens every device we ever shipped.
- **RSA Digital Signature (DS) peripheral**: the private key never becomes software-readable, and signatures are produced with HMAC assistance. This is the right place for a device identity key.
- **HMAC peripheral**: a secret in eFuse that software can use but not read. Good for deriving per-device keys.
- **JTAG is disabled automatically when security features are on**, and can be disabled on its own. UART download mode can be closed too.

What the same documentation set does not promise, and what the research record shows:

- **eFuse readout protection loses to physical attack.** CVE-2019-17391 covers fault injection against eFuse protections on ESP32 ([espressif.com advisory](https://www.espressif.com/en/news/Security_Advisory_Concerning_Fault_Injection_and_eFuse_Protections)).
- **Secure Boot v2 + Flash Encryption were bypassed with EMFI on ESP32 v3.0**, jumping straight into ROM UART download mode, with UART download "permanently disabled". CVE-2023-35818, AR2023-005, reported by Raelize and TII ([documentation.espressif.com AR2023-005](https://documentation.espressif.com/AR2023-005%20Security%20Advisory%20Concerning%20Bypassing%20Secure%20Boot%20and%20Flash%20Encryption%20Using%20EMFI%20EN.html)).
- **CPA plus fault injection bypassed secure boot and flash encryption on ESP32-C3 and C6** (AR2023-007, [Chinese version](https://documentation.espressif.com/AR2023-007%20%E5%85%B3%E4%BA%8E%E4%BD%BF%E7%94%A8%20CPA%20%E5%92%8C%20FI%20%E6%94%BB%E5%87%BB%E7%BB%95%E8%BF%87%20ESP32-C3%20%E5%92%8C%20ESP32-C6%20%E5%AE%89%E5%85%A8%E5%90%AF%E5%8A%A8%E5%8F%8A%20flash%20%E5%8A%A0%E5%AF%86%E7%9A%84%E5%AE%89%E5%85%A8%E5%85%AC%E5%91%8A%20CN.html)).
- **Flash encryption keys have been recovered by power side-channel analysis** on Espressif parts, without decapping ([courk.cc](https://courk.cc/breaking-flash-encryption-of-espressif-parts)), and a 2023 paper walks the same ground for ESP32 v3 ([eprint.iacr.org/2023/090](https://eprint.iacr.org/2023/090.pdf)).
- **The ESP32 Bluetooth controller ships undocumented vendor HCI commands.** Tarlogic found 29 commands in opcode group 0x3F that can read and write controller memory, change the MAC address, and touch flash; CVE-2025-27840. Espressif's reply is that these are internal debug commands, not remotely reachable by themselves, and that a software fix would remove them ([tarlogic.com](https://www.tarlogic.com/blog/esp32-hidden-hci-vendor-commands/), [espressif.com response](https://www.espressif.com/en/news/response_esp32_bluetooth)).

The design consequence is blunt. Anything the device holds can be extracted by someone who is willing to spend a few hundred dollars on equipment and a weekend with the board. So:

1. Treat on-device keys as *device-bound, revocable, and per-device*, never as a fleet-wide secret. A per-device key that leaks costs us one device.
2. Never make a security claim that depends on the attacker not having the hardware. Make it depend on the attacker not having our server, or not having the user's PIN, or not being able to forge a signature.
3. If a use case needs a secret that survives device capture, it does not belong on this device. It belongs behind an authenticated online service.

---

## 1.4 Secure boot and flash encryption, in the order that works

The enablement order is not a style choice. Espressif's workflow documentation is explicit that flash encryption and secure boot must be enabled in a fixed order, and a maintainer answer on the tracker confirms the trap: once Secure Boot v2 is on, flash encryption can no longer be enabled ([security-features-enablement-workflows](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/security/security-features-enablement-workflows.html), [esp-idf #16084](https://github.com/espressif/esp-idf/issues/16084)).

Practical rules for us:

- **Decide the fuse plan before the first production board.** Fuses are one-way. A dev board that got its fuses burned "just to test" is a dev board we cannot reuse, and a production line that discovers the order problem after 200 units is a recall.
- **Per-device keys, generated on-device or in a controlled provisioning step, with a recorded public half.** We need a provisioning log: device serial, public key, fuse digest, date. Without it we cannot revoke or audit anything later.
- **Close UART download and JTAG on production units, and keep a documented recovery path that does not require them.** Flipper's answer to this is a DFU bootloader plus a recovery document ([docs.flipper.net firmware recovery](https://docs.flipper.net/zero/basics/firmware-update/firmware-recovery)); Unleashed adds a stepped recovery page that starts with key combos and ends with DFU ([wiki.unleashedflip.com/start/recovery](https://wiki.unleashedflip.com/start/recovery)). Both exist because devices do get stuck in the field.
- **Assume the physical attacker wins eventually, and design the *recovery* for that case.** That means: the device can be reflashed to a known state without a vendor tool we do not control, and it never becomes e-waste because a fuse was burned wrong.

---

## 1.5 OTA: signing, rollback, and the difference between integrity and authenticity

The failure we most want to avoid is the one Marauder has: an SD-card update path that writes whatever binary it is given. A user with a Cheap Yellow Display binary on an ESP32 Marauder V6 gets a black screen and, on some boards, a UART reflash to recover ([#1294](https://github.com/justcallmekoko/ESP32Marauder/issues/1294), and a user report of exactly that from the SD path in [#595](https://github.com/justcallmekoko/ESP32Marauder/issues/595)).

Note also what Flipper's own OTA documentation says the updater checks: it loads the `.dfu`, "checks its integrity using CRC32", writes it, and validates the written data ([developer.flipper.net OTA process](https://developer.flipper.net/flipperzero/doxygen/ota_updates.html)). CRC32 is an integrity check against corruption. It says nothing about who made the image. Integrity is not authenticity, and a device whose only update check is a checksum is one crafted `.dfu` away from running someone else's code.

What our update path needs, in order of how much pain it saves:

1. **A signed manifest, not just a signed image.** Fields: image hash, image length, target hardware id and revision, minimum and current secure version, rollback counter, build timestamp, and a signature over all of it. RFC 9124 is a good field checklist even if we do not adopt CBOR/SUIT wholesale.
2. **Two independent checks at boot and at install**: signature (authenticity) and hash (integrity). Never one alone.
3. **Anti-rollback that lives outside the image.** The rollback counter goes in eFuse (ESP32-S3 secure version) or in a protected OTP area, and the bootloader refuses an image whose counter is lower than the stored one. Android's AVB rollback index is the clearest description of the pattern ([source.android.com AVB](https://source.android.com/docs/security/features/verifiedboot/avb)). Without this, "downgrade to a version with a known bug" is a one-line attack.
4. **TUF's role split, borrowed at whatever scale we can afford.** Separate keys for the root of trust, for the release index, and for the images, so a compromised build server cannot silently ship an old vulnerable image to the whole fleet (TUF spec, and the attack list in section 1.5 of it: [theupdateframework.github.io](https://theupdateframework.github.io/specification/latest/)). Uptane's director/image split matters the moment we have more than one product line ([uptane.org](https://uptane.org/)).
5. **A/B partitions with a boot-attempt counter and automatic fallback.** The device tries the new image, and if it does not confirm health within N boots, it goes back. This is the "recover" leg of NIST SP 800-193 and it is the single highest-value reliability feature on this list.
6. **Staged rollout and a kill switch** in the manifest (a "do not install versions below X" field is the same mechanism as anti-rollback, driven from the server).
7. **A visible boot state.** Report secure boot state, flash encryption state, and whether the running image is signed, on a settings screen and in the evidence metadata. A device that cannot tell you what it is running cannot be audited.

---

## 1.6 Permission models: capability, not intent

The spec (section 11) describes per-app permissions, and section 7 gives the user a native shell. These two things cannot both be true unless we say so out loud. A shell that can run `nmap`, read `/dev/mem`, and write to the case directory bypasses every permission the app layer enforces.

Android's model is the reference because it has survived a decade of hostile apps: permissions are declared at install, granted at runtime for dangerous ones, grouped so users can reason about them, and backed by kernel enforcement (UID separation, SELinux) rather than by the app framework asking nicely ([Android permissions overview](https://developer.android.com/guide/topics/permissions/overview), [AOSP app security](https://source.android.com/docs/security/overview/app-security)).

For us, on the Pi side:

- **Each plugin is a process with its own UID**, its own data directory, and a seccomp filter plus Landlock ruleset that allow exactly the syscalls and paths it declared. Landlock is designed for exactly this: an unprivileged process restricting itself and its children ([docs.kernel.org Landlock](https://docs.kernel.org/userspace-api/landlock.html)).
- **Hardware access is brokered by a service that holds the capability**, not granted to the plugin. The plugin asks the radio service for a scan; the service owns the interface, applies the scope rules, and logs the request. This is the only way "two apps cannot own the same radio at once" (spec 3.1, Hardware Manager) becomes true rather than aspirational.
- **The terminal is an operator tool with a visible, logged elevation step.** Say it in the spec: the terminal runs as an operator shell; actions that touch a radio or a case directory are logged with the case id; the user is told this the first time.
- **Signature-level permissions for anything that touches evidence**: only a signed component may write to a case directory, and only append.
- **No permission the user cannot explain in one sentence.** If a manifest line reads `hardware: ["wifi_adapter"]`, the UI should say "uses the Wi-Fi adapter, can see nearby network names". Android's permission-group lesson is that users grant what they understand and deny what they do not.

On the ESP32 side there is no OS to enforce anything, so the equivalent is: apps compiled in or loaded into a fixed set of slots, no dynamic code execution from the SD card, and hardware resources claimed through one arbiter with a compile-time-checked handle. Anything that looks like `eval` on the microcontroller is a design smell, not a feature.

---

## 1.7 Evidence integrity

The spec asks for a case directory with SHA-256 per artifact (9.2). That is the minimum, and it is not enough on its own, because a hash stored next to the file it hashes proves nothing to a third party.

What the forensic standards actually ask for ([NIST SP 800-86](https://csrc.nist.gov/pubs/sp/800/86/final), [RFC 3227](https://www.rfc-editor.org/rfc/rfc3227), [ISO/IEC 27037](https://www.iso.org/standard/44381.html)):

- **Acquire before analyse.** The original capture is written once, hashed at creation, and never modified. Analysis works on copies. RFC 3227's rule about avoiding actions that alter access times is the same principle at a smaller scale.
- **Record the environment with the artifact**: device serial, firmware version and hash, hardware module id and calibration data, the operator, the assessment id, the authorised scope, and the time source.
- **Keep a chain of custody**: who touched it, when, what they did. For a single-operator device this is a signed, append-only log rather than a paper form.
- **Anchor the hash chain so it can be checked later.** A per-case Merkle tree or a simple hash chain over records, with the head hash signed by the device key, gives a third party a way to detect later edits. Certificate Transparency's log design is the mature version of this idea ([RFC 6962](https://www.rfc-editor.org/rfc/rfc6962)).
- **Do not trust file timestamps as the only time record.** This is not theoretical. Flipper's tracker has a fix in progress for FatFs writing whole seconds into a 2-second field, which makes SD card modification times wrong ([flipperzero-firmware #4543](https://github.com/flipperdevices/flipperzero-firmware/issues/4543)), and a separate fix for RTC losing up to a second on every boot ([#4544](https://github.com/flipperdevices/flipperzero-firmware/issues/4544)). If our evidence timestamps come from FAT, they are wrong in ways a reviewer will notice.
- **Record a monotonic counter and the boot id**, so that a file's position in the sequence does not depend on the wall clock being right.

---

## 1.8 The crypto that matters in practice

We need a small set of primitives used correctly, not a large set used creatively.

- **AEAD for anything stored or transmitted**: AES-256-GCM where the hardware accelerates it, XChaCha20-Poly1305 where we want random nonces without thinking. The single most common catastrophic bug with GCM is nonce reuse, which breaks confidentiality and authenticity at once and is recoverable in practice ([nonce-respecting GCM attacks, WOOT16](https://files.usenix.org/s3fs-public/cdn/woot16-paper-bock.pdf), and a readable walkthrough of the failure mode at [frereit.de/aes_gcm](https://frereit.de/aes_gcm/)).
- **Never a counter as a nonce across reboots** unless the counter is persisted atomically. This is exactly how KRACK worked against WPA2: forcing a key reinstallation so the nonce counter restarts ([krackattacks.com](https://www.krackattacks.com/), [paper](https://papers.mathyvanhoef.com/ccs2017.pdf)).
- **Signatures for authenticity**: Ed25519 or ECDSA P-256 over a canonical encoding of the manifest. Verify with the public key in eFuse, not with a key read from flash.
- **KDF for key separation**: HKDF-SHA256 (RFC 5869) to derive per-purpose keys from a device root, so a leaked evidence key does not decrypt the update channel.
- **Constant-time comparison** for anything secret-dependent, and no secret-dependent branches in the PIN path.
- **A CSPRNG that is seeded from hardware entropy and never from `random()`**. Bruce's web UI token generator had to be moved from Arduino `random()` to `esp_random()` for exactly this reason, in a pull request that also fixes a buffer that was read past its end ([BruceDevices/firmware #3165](https://github.com/BruceDevices/firmware/pull/3165)).
- **Do not invent a cipher, a protocol, or a file format with a secret in it.** The MIFARE Classic story is the standing lesson: a proprietary stream cipher (Crypto-1) with a 48-bit key, reverse engineered from the silicon, then broken in minutes on a laptop ([Nohl and Plötz, USENIX Security 2008](https://static.usenix.org/events/sec08/tech/full_papers/nohl/nohl_html/), [Garcia et al., ESORICS 2008](https://www.cs.ru.nl/~rverdult/Dismantling_MIFARE_Classic-ESORICS_2008.pdf), background at [Wikipedia: MIFARE](https://en.wikipedia.org/wiki/MIFARE)).

---

## 1.9 Classic mistakes, with the case that proves each one

| Mistake | What it looks like | Case |
| --- | --- | --- |
| Proprietary crypto | "Our own lightweight cipher, because AES is too slow" | MIFARE Classic Crypto-1, broken 2008 ([USENIX](https://static.usenix.org/events/sec08/tech/full_papers/nohl/nohl_html/)) |
| Nonce reuse | Counter-based nonces that restart after a rekey or reboot | KRACK against WPA2 ([krackattacks.com](https://www.krackattacks.com/)) |
| Entropy downgrade in negotiation | "Let's agree on a shorter key for compatibility" | KNOB, CVE-2019-9506, Bluetooth BR/EDR ([knobattack.com](https://knobattack.com/), [paper](https://www.usenix.org/sites/default/files/cdn/sec19-antonioli.pdf)) |
| Parsing untrusted frames without bounds | Fragment/aggregation tricks across all Wi-Fi devices | FragAttacks ([fragattacks.com](https://www.fragattacks.com/), [USENIX Security 2021 paper](https://www.usenix.org/system/files/sec21-vanhoef.pdf)) |
| Unsigned or unvalidated firmware updates | Update path trusts the file it is handed | Marauder SD update ([#1294](https://github.com/justcallmekoko/ESP32Marauder/issues/1294)) |
| Default or absent credentials on a management interface | AP with a known password and web auth off | Ghost ESP defaults, `GhostNet` / `GhostNet`, auth off by default ([GhostESP FAQ](https://docs.ghostesp.net/latest/getting-started/faq/)) |
| Replay and rollback on radio protocols | Record a frame, send it later | RollJam against rolling-code remotes ([xakep.ru coverage](https://xakep.ru/2015/08/07/rolljam/)); Chinese two-factor RKE design as the countermeasure ([计算机应用 2023](https://www.joca.cn/CN/10.11772/j.issn.1001-9081.2022111802)) |
| Trusting file timestamps | Evidence times that are wrong by construction | Flipper FatFs 2-second field ([#4543](https://github.com/flipperdevices/flipperzero-firmware/issues/4543)) |
| Losing keys across a reset | Bonding keys not persisted | Flipper BLE key storage callback lost across radio reinit ([#4516](https://github.com/flipperdevices/flipperzero-firmware/issues/4516)) |
| A lock that only hides the UI | PIN screen over an unlocked data store | Momentum PIN bypass report ([#599](https://github.com/Next-Flip/Momentum-Firmware/issues/599)), see caveat in README |
| Undocumented vendor surface | "It's just a debug command" | ESP32 HCI vendor commands, CVE-2025-27840 ([tarlogic](https://www.tarlogic.com/blog/esp32-hidden-hci-vendor-commands/), [Espressif](https://www.espressif.com/en/news/response_esp32_bluetooth)) |

---

## 1.10 What would make us fail, in one page

1. A shared signing key or a shared flash encryption key across devices.
2. An update path that validates a checksum but not a signature.
3. No anti-rollback, so a downgrade is free.
4. A parser for external input (NFC, BLE, Sub-GHz, `.sub` files, `.nfc` files, plugin manifests) written without a length budget and fuzzing.
5. Evidence that can be edited after the fact with no way to detect it.
6. A PIN that protects a screen but not the storage.
7. A management interface with a default password, or with auth off.
8. A permission model enforced in the same process that the plugin runs in.
9. A build matrix so wide that no single configuration is ever tested on hardware.
10. A single maintainer with no bus factor, which is how Ghost ESP ended (see `02-comparative-teardown.md`).
