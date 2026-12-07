# 4. Lessons: findings mapped to decisions

Every item here is a decision for our firmware, not a summary. Format: the finding and its source, the decision, and where it lands in the v1.0 spec. Items marked `[CHANGES-PLAN]` change something the current plan assumes.

The ten that most change what we build are at the top. The full set follows, grouped by area.

---

## The ten that change the plan

1. **Sign and bind the update, or the update path will brick devices.** Marauder's SD-card update writes any binary it is handed and users have turned working devices into black screens ([#1294](https://github.com/justcallmekoko/ESP32Marauder/issues/1294), [#595](https://github.com/justcallmekoko/ESP32Marauder/issues/595)). `[CHANGES-PLAN]`: the update path moves from "flash a .bin" to a signed manifest carrying target hardware id, secure version, and rollback counter, with A/B partitions and automatic fallback.
2. **The spec's permission model is decorative until the terminal is dealt with.** A native shell bypasses every app permission (spec 7, spec 11). `[CHANGES-PLAN]`: the terminal is declared an operator tool with logged elevation, and plugins run as separate processes with their own UID, seccomp filter, and Landlock ruleset.
3. **Every external parser is a memory-safety surface, and this is where the mature projects actually break.** A malicious NFC tag overflowed Flipper's worker stack ([#4485](https://github.com/flipperdevices/flipperzero-firmware/issues/4485)); an external `.nfc` file overflows Momentum's loader ([#553](https://github.com/Next-Flip/Momentum-Firmware/issues/553)). `[CHANGES-PLAN]`: file loaders and radio parsers become a hardened module with length caps, no VLAs on attacker-controlled sizes, and a fuzz target in CI, before any app ships.
4. **A radio device must never transmit something other than what the operator selected.** Unleashed shipped a bug where Send could transmit a different signal than the one on screen when memory was full ([#1235](https://github.com/DarkFlippers/unleashed-firmware/issues/1235)). `[CHANGES-PLAN]`: every transmit path takes an immutable frame handle, and the UI cannot mutate a frame between selection and transmit.
5. **Evidence integrity needs a time source and an append-only record, not just SHA-256.** Flipper's FAT layer writes wrong modification times ([#4543](https://github.com/flipperdevices/flipperzero-firmware/issues/4543)) and its RTC loses up to a second per boot ([#4544](https://github.com/flipperdevices/flipperzero-firmware/issues/4544)). `[CHANGES-PLAN]`: case records get a monotonic counter, a boot id, an RTC discipline step, and a signed hash chain, with no reliance on filesystem timestamps.
6. **On-device keys are extractable by a determined attacker, so identity has to be per-device and revocable.** Secure boot and flash encryption were bypassed with EMFI (CVE-2023-35818), CPA plus fault injection on C3/C6 (AR2023-007), and flash encryption keys recovered by power analysis. `[CHANGES-PLAN]`: one key per device in eFuse, public half recorded at provisioning, revocation at the server, and no fleet-wide secret anywhere in the firmware.
7. **A wide board matrix is how projects ship boot loops on supported hardware.** Bruce: T-Display-S3 Touch stack overflow ([#3099](https://github.com/BruceDevices/firmware/issues/3099)), ESP32-C5 PSRAM boot loop ([#3144](https://github.com/BruceDevices/firmware/issues/3144)), nRF24 never working on a supported board ([#3148](https://github.com/BruceDevices/firmware/issues/3148)). `[CHANGES-PLAN]`: v1 supports a short list of boards, each with a boot self-test that asserts the radios, display, and storage it claims, and a hardware-in-the-loop check per board before release.
8. **Silent feature failure destroys trust faster than a crash.** Marauder's beacon spam transmits frames with empty SSIDs and its deauth does nothing on ESP32-C5, while the UI reports success ([#1694](https://github.com/justcallmekoko/ESP32Marauder/issues/1694)). `[CHANGES-PLAN]`: every radio feature reports a measured result (frames observed, frames acknowledged, effect confirmed) and refuses to print "done" when it only means "called".
9. **Management interfaces are attack surface, and defaults are decisions.** Ghost ESP shipped an open AP with a known password and web auth off ([FAQ](https://docs.ghostesp.net/latest/getting-started/faq/)); Bruce's web UI had an out-of-bounds read, broken upload state, and a weak token generator ([#3165](https://github.com/BruceDevices/firmware/pull/3165)). `[CHANGES-PLAN]`: the web/remote interface is off by default, binds to a per-device secret shown on screen, and is fuzzed like any other input path.
10. **Bus factor is a technical risk we can engineer around.** Ghost ESP is archived with a README that says it is dead ([repo](https://github.com/Spooks4576/Ghost_ESP)). `[CHANGES-PLAN]`: two people hold release signing keys, the build is reproducible from a public recipe, and recovery does not depend on a single vendor tool.

---

## A. Update and trust chain

**L1. Integrity is not authenticity.**
Finding: Flipper's updater checks the `.dfu` with CRC32 ([OTA docs](https://developer.flipper.net/flipperzero/doxygen/ota_updates.html)). A checksum detects corruption and says nothing about authorship.
Decision: verify a signature over a manifest that covers the image hash, and treat the checksum as a separate corruption check. Never accept an image because its checksum matched.
Where: OTA service, spec 3.1 and section on updates.

**L2. Bind the image to the hardware, or the update path becomes a bricking machine.** `[CHANGES-PLAN]`
Finding: Marauder [#1294](https://github.com/justcallmekoko/ESP32Marauder/issues/1294) and the bricked device in [#595](https://github.com/justcallmekoko/ESP32Marauder/issues/595).
Decision: the manifest carries a target id built from chip family, flash size, PSRAM, display controller, and board revision. The bootloader refuses a mismatch before writing anything. The updater refuses to start if the device cannot read its own target id.
Where: OTA + HAL board detection.

**L3. Anti-rollback lives outside the image.** `[CHANGES-PLAN]`
Finding: TUF treats rollback as a first-class attack and requires version checks against trusted metadata ([spec](https://theupdateframework.github.io/specification/latest/)); Android's AVB keeps a rollback index outside the image ([AVB](https://source.android.com/docs/security/features/verifiedboot/avb)).
Decision: monotonic secure version in eFuse plus a manifest minimum. Downgrade requires a physical recovery procedure that is documented and logged, not a server flag.
Where: bootloader, eFuse plan.

**L4. A/B with a boot-attempt counter and automatic fallback.** `[CHANGES-PLAN]`
Finding: NIST SP 800-193's recover leg ([SP 800-193](https://csrc.nist.gov/pubs/sp/800/193/final)); the field evidence that bad updates happen (Momentum [#383](https://github.com/Next-Flip/Momentum-Firmware/issues/383), Marauder [#1713](https://github.com/justcallmekoko/ESP32Marauder/issues/1713)).
Decision: two app slots, a counter in NVS/eFuse-backed storage, and a health check the new image must pass (display up, radio init, storage mount) before it is marked good. Three failed boots rolls back automatically and keeps the log.
Where: partition table, bootloader, first-boot flow.

**L5. Publish a recovery procedure that starts from a dead device.**
Finding: Flipper documents DFU recovery ([docs](https://docs.flipper.net/zero/basics/firmware-update/firmware-recovery)); Unleashed documents a stepped path from key combos to DFU ([wiki](https://wiki.unleashedflip.com/start/recovery)); Bruce's answer to a bricked M5StickC was a jumper wire on G0 ([#1115](https://github.com/pr3y/Bruce/issues/1115)).
Decision: recovery is a tested feature with a documented procedure per board, and the firmware prints the procedure on screen when it detects a failed boot loop.
Where: docs, recovery app, manufacturing test.

**L6. Staged rollout and a server-side kill switch.**
Finding: TUF's timestamp role exists to stop freeze attacks; Uptane splits director and image repos so one compromise is not fatal ([Uptane](https://uptane.org/)).
Decision: the update check returns both "what to install" and "what not to install", signed separately, so we can stop a bad release without shipping a fix first.
Where: update service.

**L7. Report the security state on the device.**
Finding: the whole ESP32 attack record (CVE-2019-17391, CVE-2020-13629, CVE-2023-35818, AR2023-007) only matters if someone can tell whether a given unit is in the protected configuration.
Decision: a settings screen and an evidence metadata field showing secure boot state, flash encryption state, image signature status, and secure version. Provisioning writes the same record to a log we keep.
Where: settings app, evidence manager.

---

## B. Keys, identity, lock

**L8. One key per device, never one key for the fleet.** `[CHANGES-PLAN]`
Finding: Espressif's own best-practice list says unique flash encryption key per device ([security overview](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/security/security.html)).
Decision: per-device keys generated at provisioning, public halves recorded with the serial. A leaked key costs one device.
Where: provisioning, key manager.

**L9. Put the device identity key where software cannot read it.**
Finding: the ESP32-S3 DS peripheral signs with a private key that software cannot access, using HMAC assistance ([DS peripheral](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/peripherals/ds.html)).
Decision: device attestation and evidence signing use DS or HMAC-backed derivation, not a key read from flash into RAM.
Where: crypto layer, evidence signing.

**L10. Do not promise that the device survives capture.**
Finding: EMFI bypass of secure boot and flash encryption (CVE-2023-35818, [AR2023-005](https://documentation.espressif.com/AR2023-005%20Security%20Advisory%20Concerning%20Bypassing%20Secure%20Boot%20and%20Flash%20Encryption%20Using%20EMFI%20EN.html)); power-analysis key recovery ([courk.cc](https://courk.cc/breaking-flash-encryption-of-espressif-parts)); the ROM downloader cannot be disabled on older ESP32 ([Habr, CVE-2020-13629](https://habr.com/ru/companies/ruvds/articles/522080/)).
Decision: anything that must survive device capture lives on the server or behind the user's PIN-derived key, and the docs say so plainly. No marketing claim of "keys cannot be extracted".
Where: threat model, user docs.

**L11. The PIN protects data, not a screen.**
Finding: a PIN lock bypass was reported on Momentum ([#599](https://github.com/Next-Flip/Momentum-Firmware/issues/599)), and a commit in the lineage adds "always autolock if pin set".
Decision: the PIN derives a key (via a KDF with a device-bound salt) that encrypts the case index and secrets. Autolock on idle, on USB detach, and on case close. Rate-limit attempts with an increasing delay stored in eFuse or protected NVS so a reflash does not reset it.
Where: lock service, case storage.

**L12. Persist pairing and bonding state across radio reinit.**
Finding: Flipper BLE bonding keys were never persisted because the key-storage callback was not re-registered after a radio rebuild ([#4516](https://github.com/flipperdevices/flipperzero-firmware/issues/4516)).
Decision: key storage is owned by a service that outlives the radio, with an explicit save/restore contract and a test that reinitialises the radio 100 times and asserts the bond survives.
Where: BLE HAL, pairing UI.

**L13. Crypto choices, fixed in one place.**
Finding: nonce reuse breaks GCM ([WOOT16](https://files.usenix.org/s3fs-public/cdn/woot16-paper-bock.pdf)); KNOB showed entropy downgrade in negotiation ([knobattack.com](https://knobattack.com/)); proprietary ciphers lose (MIFARE Crypto-1, [USENIX 2008](https://static.usenix.org/events/sec08/tech/full_papers/nohl/nohl_html/)).
Decision: AES-256-GCM for hardware-accelerated storage, XChaCha20-Poly1305 where random nonces are simpler, Ed25519 or ECDSA P-256 for signatures, HKDF-SHA256 for separation, constant-time compare, `esp_random()` never `random()`. One crypto module, reviewed once, used everywhere.
Where: crypto layer; ban on per-app crypto.

---

## C. Parsers and untrusted input

**L14. No VLA sized by a field from the wire.** `[CHANGES-PLAN]`
Finding: Flipper's Type 4 Tag reader sized a stack VLA from the tag's 16-bit CC length before any bound check ([#4485](https://github.com/flipperdevices/flipperzero-firmware/issues/4485)).
Decision: parsing code may not allocate on the stack from attacker-controlled sizes. Fixed maximum buffers, or a pool with a hard cap, and a reject path when the declared length exceeds it.
Where: NFC/BLE/Sub-GHz parsers, file loaders.

**L15. File formats are attack surface, including "our own" format.** `[CHANGES-PLAN]`
Finding: Momentum's EMV `.nfc` loader had a heap-buffer-overflow from an externally supplied file ([#553](https://github.com/Next-Flip/Momentum-Firmware/issues/553)); Momentum and Flipper both had card-controlled TLV length fixes ([#573](https://github.com/Next-Flip/Momentum-Firmware/issues/573)).
Decision: every loader gets a fuzz target, a maximum file size, a schema version, and a hard failure mode. A malformed case file must never crash the file browser.
Where: evidence manager, app loaders, plugin manifests.

**L16. Assert the effect, not the call.**
Finding: Marauder beacon spam transmitted empty SSIDs and deauth did nothing on ESP32-C5 while the feature reported running ([#1694](https://github.com/justcallmekoko/ESP32Marauder/issues/1694)); CSI motion monitor sat at 0 frames per second after a failed join ([#1690](https://github.com/justcallmekoko/ESP32Marauder/issues/1690)).
Decision: each radio feature returns a structured result: what was attempted, what was observed on air, what the peer acknowledged, and a confidence. The UI shows "sent 120 frames, 0 acknowledgements" instead of "done".
Where: every app in spec 4, defensive center in spec 5.

**L17. Never transmit a frame that differs from the selected one.** `[CHANGES-PLAN]`
Finding: Unleashed, "Send can transmit a different signal than the one on screen" with delete-on-full enabled ([#1235](https://github.com/DarkFlippers/unleashed-firmware/issues/1235)).
Decision: transmit takes an immutable handle to a frame that is pinned in memory until the transmit completes. The "delete old signals when full" policy refuses to evict a pinned frame and reports it.
Where: Sub-GHz app, RF HAL, storage policy.

**L18. Truncated captures must fail loudly.**
Finding: Bruce silently truncates KeeLoq/DoorHan frames to 52 bits because the RMT RX buffer holds 64 symbols, and the decoder just ignores them ([#3157](https://github.com/BruceDevices/firmware/issues/3157)).
Decision: capture APIs return a completeness flag and the symbol count. The UI shows "capture may be truncated (buffer full)" and the evidence record stores it. Decoders that cannot decode a truncated frame say why.
Where: RF HAL, Sub-GHz app, evidence metadata.

**L19. Emulation timing is part of correctness.**
Finding: Unleashed's MIFARE Classic emulation replies 1.5 to 5 times slower than a real card, which breaks readers ([#1252](https://github.com/DarkFlippers/unleashed-firmware/issues/1252)).
Decision: any emulation feature has a timing budget in the acceptance test, measured against a real card or a reference reader, and the app shows the measured latency.
Where: NFC lab, test rig.

---

## D. Memory and resource budgets

**L20. Budget heap and stack per feature, and measure it in CI.**
Finding: Bruce needed a heap-reduction PR for boards without PSRAM ([#3139](https://github.com/BruceDevices/firmware/pull/3139)) and a stack increase for a touch input task ([#3185](https://github.com/BruceDevices/firmware/pull/3185)); Marauder has a whole roadmap of heap-churn issues ([#1621](https://github.com/justcallmekoko/ESP32Marauder/issues/1621), [#1626](https://github.com/justcallmekoko/ESP32Marauder/issues/1626), [#1627](https://github.com/justcallmekoko/ESP32Marauder/issues/1627)); Momentum OOMs on ordinary Sub-GHz flows ([#567](https://github.com/Next-Flip/Momentum-Firmware/issues/567)).
Decision: a documented budget per app and per service, `uxTaskGetStackHighWaterMark` and largest-free-block reporting behind a diagnostics screen, and a CI job that fails when a budget is exceeded.
Where: task manager (spec 3.1), performance section (spec 17).

**L21. Ownership-swapped buffers instead of shared ones.**
Finding: Marauder's reliability roadmap moves capture output to ownership-swapped buffers and defers promiscuous callbacks through a bounded event ring ([#1624](https://github.com/justcallmekoko/ESP32Marauder/issues/1624), [#1622](https://github.com/justcallmekoko/ESP32Marauder/issues/1622)).
Decision: producers hand a full buffer to a consumer and take an empty one from a pool of two; callbacks never allocate and never block. The event bus drops with a counter rather than growing.
Where: HAL capture paths, event manager (spec 3.1).

**L22. Memory pressure is a state with defined behaviour.**
Finding: Flipper crashed on an NFC read under pressure instead of showing a dialog ([#4513](https://github.com/flipperdevices/flipperzero-firmware/issues/4513)); Momentum crashed emulating a missing file ([#592](https://github.com/Next-Flip/Momentum-Firmware/issues/592)).
Decision: three states (normal, constrained, critical) with defined actions per app: refuse to start a capture, stop a background scan, never kill an active evidence write. The user sees the state.
Where: task manager, app lifecycle (spec 8.2).

**L23. Do not let an allocator bug be the root cause.**
Finding: Unleashed found `realloc()` reading past the old block and `calloc()` missing an overflow check in Furi ([#1238](https://github.com/DarkFlippers/unleashed-firmware/issues/1238)).
Decision: on the ESP32 side, a small checked allocator wrapper with size caps and a poison pattern in debug builds. On the Pi side, use the libc allocator and turn on hardening flags; do not write our own.
Where: platform layer.

**L24. Prefer static allocation for anything that runs at boot.**
Finding: the pattern across all four projects: boot paths that allocate, then fail in unpredictable ways on boards with less RAM.
Decision: UI objects, radio state, and the event ring are statically allocated. Dynamic allocation is for case data and app payloads only.
Where: boot, UI, HAL.

---

## E. Board matrix and HAL

**L25. Detect capability, do not trust the board name.** `[CHANGES-PLAN]`
Finding: Ghost ESP's BFFB SD card never worked because the board only had a generic target ([#117](https://github.com/Spooks4576/Ghost_ESP/issues/117)); Bruce's nRF24 never started on a supported board ([#3148](https://github.com/BruceDevices/firmware/issues/3148)).
Decision: each module reports presence and identity at boot (I2C/SPI probe, ID register, expected chip id). The UI lists what is actually there, and an app that needs a missing module says which one and why.
Where: HAL (spec 10), hardware manager (spec 3.1).

**L26. A boot self-test that fails loudly.**
Finding: Bruce's ESP32-C5 build loops silently on PSRAM errata ([#3144](https://github.com/BruceDevices/firmware/issues/3144)); Marauder's Cardputer build shows a black screen with `StoreProhibited` on serial only ([#1655](https://github.com/justcallmekoko/ESP32Marauder/issues/1655)).
Decision: boot prints and stores a self-test record: display, touch, storage, each radio, power monitor. If a claimed subsystem fails, the device boots into a diagnostic screen with the failure and the recovery instructions instead of a blank screen.
Where: boot flow, recovery app.

**L27. Cap v1 boards deliberately.** `[CHANGES-PLAN]`
Finding: the board-request flood in every tracker (Ghost ESP's issue list is dominated by it) and the resulting untested combinations.
Decision: v1 supports a named short list. Adding a board requires a self-test pass on real hardware and a line in the supported matrix. "It compiles" is not support.
Where: build system, docs.

**L28. Antenna and RF calibration are data, not constants.**
Finding: the Russian Sub-GHz measurements show the range difference comes from the antenna and matching, not the transceiver chip ([Habr](https://habr.com/ru/articles/795253/)); the Flipper community solves it with external modules on the GPIO header.
Decision: an antenna profile record per module (gain, band, calibration date) stored with the device profile and copied into evidence metadata. Frequency accuracy is calibrated per unit, not assumed.
Where: RF lab (spec 4.4), evidence metadata.

**L29. One arbiter for every radio and bus.**
Finding: the "not found" class of bug in Bruce and Marauder comes from shared SPI buses and two owners ([#3148](https://github.com/BruceDevices/firmware/issues/3148), [#3142](https://github.com/BruceDevices/firmware/issues/3142)).
Decision: a single resource manager hands out exclusive leases with a timeout, logs the holder, and refuses nested claims. Apps never touch a bus directly.
Where: hardware manager (spec 3.1).

---

## F. Persistence and evidence integrity

**L30. Every write that matters is atomic.** `[CHANGES-PLAN]`
Finding: Bruce wiped `bruce.conf` after an NTP time set ([#3103](https://github.com/BruceDevices/firmware/issues/3103)); Momentum corrupted `.sub` files after transmit ([#564](https://github.com/Next-Flip/Momentum-Firmware/issues/564)); Flipper wrote 0-byte files on exFAT in fragmented directories ([#4464](https://github.com/flipperdevices/flipperzero-firmware/issues/4464)).
Decision: write to `name.tmp`, flush, verify, rename. For case data, an append-only journal plus periodic compaction. Never edit a file in place while another component may read it.
Where: storage service, config manager.

**L31. Time is a recorded fact, not a filesystem property.** `[CHANGES-PLAN]`
Finding: FAT's 2-second field and the RTC losing a second per boot ([#4543](https://github.com/flipperdevices/flipperzero-firmware/issues/4543), [#4544](https://github.com/flipperdevices/flipperzero-firmware/issues/4544)).
Decision: every evidence record carries UTC time from the RTC, the monotonic tick count since boot, a boot id, and a "time source" field (RTC, GPS, NTP, manual). If the clock was never set, the record says so.
Where: evidence manager (spec 9.2), GPS app.

**L32. Hash at acquisition, sign the chain.**
Finding: NIST SP 800-86 and RFC 3227 on acquisition before analysis and on recording times and actions ([SP 800-86](https://csrc.nist.gov/pubs/sp/800/86/final), [RFC 3227](https://www.rfc-editor.org/rfc/rfc3227)); RFC 6962 for the append-only log pattern ([RFC 6962](https://www.rfc-editor.org/rfc/rfc6962)).
Decision: on capture, write the artifact once, hash it, append a record {case id, artifact, sha256, size, time, source, device} to a hash chain, and sign the head with the device key at case close. Analysis copies the artifact and records the derivation.
Where: evidence manager (spec 9.2), case export.

**L33. Make the case directory verifiable by a third party.**
Finding: ISO/IEC 27037's chain-of-custody expectations ([ISO 27037](https://www.iso.org/standard/44381.html)); the practical fact that a hash sitting next to its own file proves nothing.
Decision: `hb case verify CASE-0001` recomputes the chain, checks signatures, and prints the first inconsistency. Export includes the public key and the verification recipe.
Where: files app, CLI (spec 9.1).

**L34. Never lose an in-progress capture to a shutdown.**
Finding: the recurring pattern of power events during writes across all four projects; spec 8.2 already forbids killing apps doing captures.
Decision: capture files are written continuously with a length-prefixed record format, so a truncated tail is recoverable. On boot, orphaned captures are repaired and listed as "recovered".
Where: storage service, app lifecycle.

---

## G. Permissions, plugins, terminal

**L35. The terminal is an operator tool with logged elevation.** `[CHANGES-PLAN]`
Finding: spec 7 provides a native shell; spec 11 claims app-level permission enforcement. Both cannot hold silently.
Decision: state it in the spec: the terminal runs as an operator shell. Actions that touch radios, case data, or the network namespace require an explicit elevation that is logged with the case id and shown in the case record.
Where: spec 7 and 11 (documentation change), terminal app.

**L36. Plugins are processes, not modules.** `[CHANGES-PLAN]`
Finding: the Android model works because the kernel enforces it ([AOSP app security](https://source.android.com/docs/security/overview/app-security)); Landlock exists precisely to let an unprivileged process confine itself and its children ([Landlock](https://docs.kernel.org/userspace-api/landlock.html)).
Decision: each plugin runs as its own UID in its own process, with a Landlock ruleset for its data directory and declared paths, a seccomp allowlist, and no direct device access. Hardware goes through the broker service. On the ESP32, no dynamic code at all.
Where: app manager (spec 8.4), HAL.

**L37. Scope enforcement must live below the app.**
Finding: nmap does not ask permission; the spec's own review already flagged this. Android's lesson is that framework-level checks are not enforcement.
Decision: each assessment runs in a network namespace whose egress is limited to the authorised scope, with a default-deny rule and a log of blocked attempts. The app-layer check is a UX guardrail on top.
Where: assessment workflow (spec 6.1), network service.

**L38. Permissions must be explainable.**
Finding: Android's permission groups exist because users cannot evaluate raw capability strings ([Android permissions](https://developer.android.com/guide/topics/permissions/overview)).
Decision: each permission has a one-sentence user-facing description and an example of what it can see. The install screen shows the group, not the token.
Where: app manager UI (spec 8.4), settings.

---

## H. Network services and defaults

**L39. Off by default, secret by default.** `[CHANGES-PLAN]`
Finding: Ghost ESP's AP password equals its SSID and web auth is off ([FAQ](https://docs.ghostesp.net/latest/getting-started/faq/)); Bruce's web UI needed hardening for upload handling and token generation ([#3165](https://github.com/BruceDevices/firmware/pull/3165)).
Decision: no AP, no web server, no SSH, no ADB-style service on first boot. Enabling one generates a per-device secret shown on the device screen, with a forced change and an idle timeout. Auth is mandatory, not optional.
Where: services, settings app.

**L40. Treat the web UI as internet-facing code.**
Finding: the Bruce upload path read past a buffer, never reset its state, and looped forever on a missing card ([#3165](https://github.com/BruceDevices/firmware/pull/3165)).
Decision: the web UI gets the same review as a network service: request size limits, streaming parse with explicit lengths, CSRF tokens, session expiry, and a fuzz target for the upload and file browser endpoints.
Where: web UI, test plan.

**L41. Radio transmissions respect a country profile that the user can see.**
Finding: Russian field users treat regional restrictions as a defect to remove ([Habr](https://habr.com/ru/companies/bastion/articles/820279/)); the spec already requires a country profile in the RF lab (spec 4.4).
Decision: the country profile sets allowed bands, power, and duty cycle; the UI shows the active profile and what it blocks; changing it requires an explicit acknowledgement that is logged. No hidden restrictions, and no silent unlock either.
Where: RF lab, settings, docs.

---

## I. Project, process, and field support

**L42. Two people hold release keys; the build is reproducible.**
Finding: Ghost ESP is archived, README says it is dead ([repo](https://github.com/Spooks4576/Ghost_ESP)).
Decision: release signing requires two key holders, the build recipe is in the repo and pinned, and a third party can rebuild a release and match the hash.
Where: repo, release process.

**L43. One support channel is not a support channel.**
Finding: a Ghost ESP user could not use the only support channel because it was Discord-only ([#118](https://github.com/Spooks4576/Ghost_ESP/issues/118)).
Decision: issues on the repo, plus a searchable FAQ, plus a documented recovery page. Chat is optional, never the only route.
Where: docs, community.

**L44. Do not depend on one vendor service for builds.**
Finding: Ghost ESP's custom build workflow failed with no access to Cloudflare R2 ([#150](https://github.com/Spooks4576/Ghost_ESP/issues/150)).
Decision: the release build runs on a self-hosted runner or a public CI with no proprietary storage dependency for the artifacts we ship.
Where: CI.

**L45. Field telemetry, opt-in and minimal.**
Finding: none of these projects can tell whether a release caused the crashes users report; every regression is reconstructed from issue text.
Decision: opt-in crash reports with firmware version, board id, reset reason, and a stack hash. No case data, no location, no SSIDs. Documented in one paragraph.
Where: diagnostics app, privacy doc.

**L46. Keep a decision log and a public changelog that names risk.**
Finding: the projects with the healthiest trackers (Unleashed) are the ones whose commits state the blast radius.
Decision: `DECISIONS.md` records every security-relevant choice with the alternative rejected and the date. Release notes state security fixes plainly, without euphemism.
Where: repo.

---

## How to test this, concretely

These are the test capabilities the lessons require. Each is a real deliverable, not a slogan.

1. **Parser fuzzing in CI.** libFuzzer or AFL++ targets for: `.sub` and `.nfc` loaders, plugin manifests, the web upload endpoint, and each radio frame parser. Build with ASan/UBSan. A crash is a failing test.
2. **Power-cut rig.** A relay on the USB power line, scripted to cut power at randomised offsets during a config write, a capture write, and an update. After 500 cycles, the device must boot, the config must be either old or new, and no case file may be corrupt without being marked recovered.
3. **Update abuse tests.** Feed the updater: an unsigned image, an image for another board, a truncated image, an image with a valid signature but a lower secure version, and a valid image with a corrupted tail. Each must be rejected with a specific reason and no brick.
4. **Radio effect assertions.** For transmit features, a second device (or an SDR) confirms the frame that went out matches the frame selected, byte for byte, including SSIDs, and that the UI's reported count matches what was observed.
5. **Hardware-in-the-loop boot test per supported board.** Boot, run the self-test, assert display, storage, and every claimed radio are present, then run one scan per radio. No board enters the supported list without this passing.
6. **Time discipline test.** Boot with the RTC unset, set it, reboot, and verify that evidence records remain ordered by monotonic counter and that the "time source" field is honest.
7. **Permission escape test.** A deliberately hostile plugin tries to open a raw socket, read another app's data directory, and write to the case directory. All three must fail and be logged.
8. **Long-run soak.** 72 hours with radios scanning, storage writing, and the UI cycling, watching heap high-water, largest free block, and task stack watermarks. This is the test that finds the bugs the issue trackers are full of.
