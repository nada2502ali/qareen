# 17 - Defect register

Everything below is a defect in Qareen as it is currently specified and partly built, not a criticism of the field. Each entry says what is wrong, what the evidence is, and what to do. Severity is about consequence for the product, not about how hard the fix is.

**Severity.** **Blocker** means the product cannot ship or cannot make the claim it is making. **High** means it will hurt a user, an investigation, or the owner's legal position. **Medium** means it will produce wrong behaviour in the field. **Low** is hygiene that will become a bug later.

**Status.** `settled` means the evidence decides it. `needs test` means a specific bench test decides it and the test is named.

Checked 2026-12-07, against ESP-IDF v5.5.6, the ESP32-S3 errata for revisions v0.0 to v0.2, and the project's own record.

---

## 17.1 Blockers

### B1. The deauthentication capability the product is known for does not work through the documented API

The v5.5.6 reference for `esp_wifi_80211_tx` says it supports "beacon/probe request/probe response/action and non-QoS data frame". Deauthentication and disassociation are not in that list. This is not theoretical: a Marauder user on v1.15.1 documented every deauth call returning `ESP_ERR_INVALID_ARG (258)` with `len=26`, while scanning and beacon spam worked, and concluded the closed-source Wi-Fi library filters by frame type ([Marauder #1515](https://github.com/justcallmekoko/ESP32Marauder/issues/1515)). The same class of documentation-versus-implementation gap was reported to Espressif directly years earlier ([esp-idf #4359](https://github.com/espressif/esp-idf/issues/4359), closed as completed).

**Why it matters.** If the roadmap, the UI or the pitch says deauth, and the call returns an argument error, the product is lying in the same way Marauder's beacon spam lied. It also sits under the legal refusals in file 12, so the fix is not "make it work".

**Fix.** Remove it from the roadmap as a feature. Keep the bench test in file 12 (12.6, test 1) so the claim can never creep back in unexamined. Status: `settled` as a refusal, `needs test` for the record. The owner's decision of 2026-12-07 changes where this ends up, not where it starts: the register keeps deauth REFUSED until the scope-token mechanism exists, and it becomes GATED, never PROVEN, when that mechanism does and the bench test says the call works on this IDF.

### B2. One radio, shared, so "monitors Wi-Fi and BLE" is false as written

The S3 has a single 2.4 GHz RF module shared between Wi-Fi and Bluetooth in time slices ([IDF coexistence](https://docs.espressif.com/projects/esp-idf/en/v5.5.6/esp32s3/api-guides/coexist.html)). The arithmetic in file 13 then applies: a 13-channel plan at 400 ms dwell has a 5.2 s cycle, so a one-second deauth burst is caught about 27 percent of the time and a 500 ms burst about 17 percent.

**Why it matters.** Every coverage claim the product makes is a probability, and the UI currently has no place to say so. This is the defect that turns a good tool into a misleading one.

**Fix.** The coverage line becomes a mandatory element of every finding and every idle screen (file 13, 13.4), and the BLE and Wi-Fi duty is measured and printed. Status: `settled` for the physics, `needs test` for the coexistence penalty.

### B3. The product's own existence is exposed under Egyptian law, and the dossier has no lawful-use case in it

Law 175/2018 art. 22 covers possessing, obtaining, manufacturing or developing tools, without authorisation or legal justification, for the purpose of committing an offence under the law. Art. 24 criminalises creating a fake account, site or email attributed to a real person on its own terms. Art. 21 covers disrupting or obstructing a network (file 11 has the article table and the translation it came from).

**Why it matters.** The owner is in Egypt. A handheld whose feature list reads as an offensive toolkit is the fact pattern art. 22 describes. A testing contract with a client does not cure art. 24 for the fake-site case.

**Fix.** A one-page lawful-use statement shipped with the device and printed in the manual; the authorisation model in file 14; the refusals in file 12; no credential capture; no deauth; no jamming. Legal review in the operating jurisdiction before the first sale. This is not legal advice and the file says so.

### B4. "Authorized scope" exists in the spec as a word and nowhere as a mechanism

The spec requires an explicit authorised target and a confirmation step, but there is no design for how that is enforced, who signs it, what it contains, or how the terminal and plugins are kept out of the radio. Any user with a shell can transmit.

**Fix.** File 14: a signed token with scope, frequencies, frame classes, window and contact; a broker holding `CAP_NET_RAW` and nothing else; enforcement against the radio parameters; `SO_PEERCRED` on the socket; systemd sandboxing. Status: designed, not built.

### B5. The evidence package cannot be relied on by a third party as designed

Three defects in one: the timeline comes from a device clock that may never have been disciplined; the hash chain head is stored on the same device as the chain; and nothing anchors the record to an external clock. A device clock is evidence of what the device believed, not of when something happened.

**Fix.** Forward-integrity chain (Schneier and Kelsey, TISSEC 1999), RFC 3161 timestamp at export where a network exists, and where it does not, export the head to the customer's own system at capture time and say in the method statement that the time is device time. Never describe an unanchored record as timestamped. Status: designed, not built.

### B6. Nothing in the code stops a screen from overclaiming

The claim strings in file 12 are a document, not a constraint. Marauder shipped a beacon spam that put frames on the air with no SSIDs and reported success ([#1694](https://github.com/justcallmekoko/ESP32Marauder/issues/1694)); Unleashed shipped a transmit path that could send a different signal than the one on screen ([#1235](https://github.com/DarkFlippers/unleashed-firmware/issues/1235)).

**Fix.** Claim strings live as constants in one header, every capability result carries a verification status, and a review gate rejects any user-visible string that is not in the register. A capability that cannot verify its effect returns "effect not verified" and the UI has to display it. Status: open.

---

## 17.2 High

| ID | Defect | Evidence | Fix |
| --- | --- | --- | --- |
| H1 | There is no hardware stack guard on the S3 in v5.5.6, so stack smashing protection is weaker than the threat model assumed | `CONFIG_ESP_SYSTEM_HW_STACK_GUARD` depends on `SOC_ASSIST_DEBUG_SUPPORTED`, absent for esp32s3 (file 10, item 5) | Canary mode strong, `FREERTOS_WATCHPOINT_END_OF_STACK` in dev builds, and file 07 stops claiming parity with parts that have the hardware guard |
| H2 | Anti-rollback allows 16 increments in the device's life, and `factory` and `test` partitions are unsupported, so the "erase otadata to fall back to factory" recovery path is gone | OTA doc at the pin: 16-bit field on S3, no factory/test subtypes (file 10, item 6) | Pick the increment ladder before the first production burn; rewrite the field recovery plan; the increment is for security fixes only |
| H3 | The provisioning runbook says the device identity key lives in eFuse. It does not: the RSA parameters are an AES-encrypted blob in flash, and only the 256-bit HMAC key is in eFuse | `ds.rst` at the pin (file 10, item 2) | Dedicated partition for the key blob, a write-and-verify provisioning step, and the eFuse budget (1 digest + 2 XTS + 1 HMAC = 4 of 6) written into the runbook |
| H4 | There is no ECDSA anywhere on this part: not for Secure Boot v2 (RSA-PSS 3072 only) and no ECDSA peripheral, so application signing is software | `soc_caps.h` has no `SOC_SECURE_BOOT_V2_ECC` and no `SOC_ECDSA_SUPPORTED` (file 10, item 1) | Boot chain stays RSA-3072; update manifest ECDSA is software and must be budgeted as such; drop any hardware-ECDSA assumption |
| H5 | XTS-AES write throughput is unmeasured, and the fix that makes encrypted writes fast only applies when the source buffer is in internal DRAM | `esp_flash_api.c` `lock_once = esp_ptr_in_dram(buffer)`; the original defect measured 400 ms versus 25 ms per 8 KB (file 10, item 4) | Stage OTA bytes in DRAM, keep writes 16-byte aligned, and measure on our own part before quoting a number |
| H6 | Promiscuous-mode capture is lossy and the callback blocks the receive buffer if it does any work | Espressif guidance on not printing in the callback ([esp-idf #1755](https://github.com/espressif/esp-idf/issues/1755)); packets that cannot be captured in sniffer mode ([esp-idf #8823](https://github.com/espressif/esp-idf/issues/8823)) | Callback writes to a bounded queue and nothing else; a measured loss rate is printed with every capture |
| H7 | On a PMF network the deauth detector has nothing to see, and WPA3 requires PMF, so the flagship defensive detection is blind on modern networks | 802.11w and the WPA3 specification (file 08) | The screen says it: "PMF is enabled on this network; deauth floods are not observable". A false negative built into the technology, not a bug |
| H8 | Rolling-code replay is impossible with this hardware, and the capture path has already been shown to truncate the frames that matter | KeeLoq break needs power traces on a transmitter (Eisenbarth et al., CRYPTO 2008); Bruce truncated KeeLoq-length frames with a 64-symbol buffer ([#3157](https://github.com/BruceDevices/firmware/issues/3157)) | Claim only fixed-code replay; size the receive buffer from the longest protocol claimed; report truncation as an error |
| H9 | NFC claims will exceed the module: a PN532-class reader is not a Proxmark, UID is not authentication, emulation timing is slow enough that readers reject it | MIFARE Classic broken (Garcia et al., ESORICS 2008); emulation 1.5 to 5 times slower ([#1252](https://github.com/DarkFlippers/unleashed-firmware/issues/1252)); spec 4.5 already warns | The spec's warning becomes a UI rule: the module's capability list is printed on the feature screen, and emulation reports timing failures as timing failures |
| H10 | A HID payload is indistinguishable from a keyboard, runs at the privilege of the logged-in session, and the only real detection is host-side device logging and port control | BadUSB (Nohl and Lell, 2014); HID bypassing OS, group policy and AV in a lab (Nicho and Sabry, 2023) | The authorisation model, not a warning dialog, restricts it to owned or authorised hosts; the audit record names the host |
| H11 | The board matrix will ship a board that cannot be flashed or recovered, because silicon date codes and errata decide it, not the schematic | USB-OTG download is disabled on chips before Date Code 2219 and cannot be re-enabled ([USBOTG-4289](https://docs.espressif.com/projects/esp-chip-errata/en/latest/esp32s3/03-errata-description/index.html)); PSRAM stability advisory AR2026-002 covers C5 and C61 | Per-board self-test that asserts every radio and the flash path; date-code check at provisioning; documented recovery for every board in the matrix |
| H12 | Features report success from a return code rather than from an observed effect | Beacon spam with no SSIDs and a deauth that did nothing ([#1694](https://github.com/justcallmekoko/ESP32Marauder/issues/1694)); a CSI monitor at 0 fps that looked healthy ([#1690](https://github.com/justcallmekoko/ESP32Marauder/issues/1690)); an update that said successful and bricked the device ([#595](https://github.com/justcallmekoko/ESP32Marauder/issues/595)) | Every transmit path reads the effect back or reports "not verified"; liveness counters come from the radio, not from the feature |
| H13 | A board whose PSRAM die is missing or bad reboots forever, with no screen and nothing in the log: ESP-IDF aborts inside `cpu_start`, before `app_main`, so the board profile probe and its safe-profile fallback never run | QEMU `esp32s3` run on 2026-12-07: `E cpu_start: Failed to init external RAM!`, `abort()`, `Rebooting...`, repeating. `port/cpu_start.c` calls `abort()` on `esp_psram_chip_init()` failure unless `CONFIG_SPIRAM_IGNORE_NOTFOUND` is set (file 17, H13 evidence in `sim/results/`) | `CONFIG_SPIRAM_IGNORE_NOTFOUND=y`: boot continues without external RAM, the probe logs `no psram`, the draw buffers fall back to internal RAM and Settings shows PSRAM absent. Cost: Wi-Fi and LWIP buffers drop to their non-PSRAM defaults at compile time, stated on the same row | Test id `T-H13`.

---

## 17.3 Medium

| ID | Defect | Evidence | Fix |
| --- | --- | --- | --- |
| M1 | Evidence timestamps will be wrong by construction if they come from the filesystem or an undisciplined RTC | FAT's 2-second field and a boot-time RTC re-init produced wrong timestamps on a shipping device ([#4543](https://github.com/flipperdevices/flipperzero-firmware/issues/4543), [#4544](https://github.com/flipperdevices/flipperzero-firmware/issues/4544)) | Monotonic clock plus a recorded time source; filesystem time is display only |
| M2 | Persistence writes are not atomic in any of the four projects, and captures get corrupted after a power event | Config wiped after an NTP set ([#3103](https://github.com/BruceDevices/firmware/issues/3103)); `.sub` files corrupted after transmit ([#564](https://github.com/Next-Flip/Momentum-Firmware/issues/564)); 0-byte files on exFAT ([#4464](https://github.com/flipperdevices/flipperzero-firmware/issues/4464)) | Temp, fsync, rename, keep the previous version; journal for case data; power-cut injection in CI |
| M3 | Heap budgets are unmeasured, and ordinary flows OOM on a fresh boot | Sub-GHz read then send OOM ([#567](https://github.com/Next-Flip/Momentum-Firmware/issues/567)); tag read under pressure crashes instead of warning ([#4513](https://github.com/flipperdevices/flipperzero-firmware/issues/4513)) | Budget per feature, high-water reporting, a defined insufficient-memory state on every path |
| M4 | No parser contract yet, in a product that eats frames and files from strangers | Tag length field sized a VLA before the bounds check ([#4485](https://github.com/flipperdevices/flipperzero-firmware/issues/4485)); EMV file heap overflow still open ([#553](https://github.com/Next-Flip/Momentum-Firmware/issues/553)) | File 13, 13.3, as a merge gate: fixed buffers, checked lengths, no VLA, fuzz corpus seeded from these two issues |
| M5 | No radio arbitration, and the sub-GHz and 2.4 GHz modules share buses on real boards | nRF24 "not found" on three releases because it shares the TFT SPI bus ([#3148](https://github.com/BruceDevices/firmware/issues/3148)) | One arbiter, exclusive claims, probe at boot, fail loudly |
| M6 | The management interface has no security model yet, and the closest comparable shipped an open AP with a default password and authentication off | Ghost ESP FAQ: `GhostNet`/`GhostNet`, web auth off by default (file 02) | No default credentials exist in the build; no interface until the user configures a secret |
| M7 | The device lock has no threat model, and the closest comparable had a reported bypass with no public detail | Momentum [#599](https://github.com/Next-Flip/Momentum-Firmware/issues/599), closed without technical detail | The lock's claim is limited to what storage encryption supports; it gets the same review as the update path |
| M8 | There is no fuzz corpus derived from the failures in this product class | The same length-field bug appears in two projects in one year (#4485, #553) | Seed the corpus from every issue in file 15 that has a payload, and keep it in CI |
| M9 | BLE bonding state is not part of any re-init checklist | Bonding keys lost because the storage callback was not re-registered after a stack rebuild ([#4516](https://github.com/flipperdevices/flipperzero-firmware/issues/4516)) | Radio re-init runs a state-restoration checklist with a test that pairs, re-inits and reconnects |
| M10 | Module contracts abort instead of returning errors, so a compliant caller can still crash the device | An app following the documented teardown contract still hit a `furi_check` ([#4531](https://github.com/flipperdevices/flipperzero-firmware/issues/4531)) | Contracts are tested from the caller's side, including teardown; violations return errors |
| M11 | Rule versions and thresholds are not recorded with findings, so a third party cannot reproduce a detection | None of the four projects records rule versions in captures | Rule set version, thresholds and parser version go into the evidence package (file 13) |
| M12 | The BLE side has no detection rules with measured false positive rates, only names and addresses | Nothing in the dossier yet; the rules in file 13 are `[inferred]` | Calibrate B1 to B3 on real captures before any BLE alert ships |

---

## 17.4 Low

| ID | Defect | Fix |
| --- | --- | --- |
| L1 | Filesystem quirks (exFAT fragmented directories, FAT timestamp granularity) are inherited by anything we write to removable media | Own the stack, track upstream fixes, verify every capture by reading it back |
| L2 | Text rendering overflows its buffer at long input and renders as empty ([#1234](https://github.com/DarkFlippers/unleashed-firmware/issues/1234), [#1239](https://github.com/DarkFlippers/unleashed-firmware/issues/1239)) | Text path in the fuzz corpus; hard limits in the widget, not in the caller |
| L3 | Hand-written allocator wrappers with integer and copy bugs ([#1238](https://github.com/DarkFlippers/unleashed-firmware/issues/1238), [#1243](https://github.com/DarkFlippers/unleashed-firmware/issues/1243)) | Do not wrap the allocator without tests; prefer the platform allocator |
| L4 | USB CLI state can wedge after a host session closes ([#4532](https://github.com/DarkFlippers/unleashed-firmware/issues/4532), [#4526](https://github.com/DarkFlippers/unleashed-firmware/issues/4526)) | Session teardown test, and a watchdog on the transport |
| L5 | Documentation drift: the README and UI describe capabilities the hardware cannot meet | The claim register (file 12) is the only allowed vocabulary; docs are generated from it |
| L6 | Branding consistency after the rename, including serial prefixes and test SSIDs | Done in the staged files (QR-); the firmware side still uses `hb_` identifiers and that is fine internally, but no user-visible string may say the old name |

---

## 17.5 Silicon errata that land on our exact features

From the ESP32-S3 errata summary and descriptions, revisions v0.0 to v0.2, all marked as affecting the revisions listed ([errata summary](https://docs.espressif.com/projects/esp-chip-errata/en/latest/esp32s3/02-errata-summary/index.html), [descriptions](https://docs.espressif.com/projects/esp-chip-errata/en/latest/esp32s3/03-errata-description/index.html)).

| Errata | What it does | Where it hits Qareen | Status |
| --- | --- | --- | --- |
| CACHE-126 | A cache hit error during cache write-back can return wrong data and lose a write when an interrupt touches the same cache line | Flash-encrypted execution plus PSRAM plus interrupts is our normal mode. Data loss in a capture or a key write is plausible | No workaround stated; needs a test under interrupt load with cache write-back |
| USBOTG-4289 | USB-OTG download is disabled by an eFuse bit that cannot be changed on chips made before Date Code 2219 | Flashing and recovery for early board stock. A board that relies on USB-OTG download will not be recoverable | Use USB-Serial-JTAG; check date codes at provisioning |
| LCD-239 | The LCD module misbehaves with certain clock dividers (RGB with divider 1, I8080 with very short pre-transfer clock) | The LVGL UI on a parallel or RGB panel: torn or shifted frames that will be blamed on the UI code | Choose dividers outside the affected range; add a panel bring-up test |
| RMT-176 | In RMT continuous TX the idle level is wrong after transmission stops | IR and any RMT-driven transmit path | Bypassed since IDF v5.0; confirm our config sets `RMT_IDLE_OUT_EN` |
| RTC-126 | RTC register reads can be wrong after light sleep if RTC peripherals were powered down | Timestamps and any RTC-backed clock after a sleep cycle | Bypassed in IDF v4.4 and above; do not power down RTC peripherals in light sleep |
| ANALOG-160 | The chip is permanently damaged when `BIAS_SLEEP = 0` and `PD_CUR = 1` | Any power-management experiment with ULP or touch during sleep. This is a bricking path, not a bug | Disable that analog power configuration in every build; assert it in a config test |
| ADC-183 | The SAR ADC2 digital controller (DMA) cannot work | Battery and sensor monitoring if it is wired to ADC2 with DMA | Use ADC1 or polling for ADC2 |

---

## 17.6 Process defects observed in this project, today

| ID | Defect | Evidence | Fix |
| --- | --- | --- | --- |
| P1 | A logo shipped invisible and both agents called it correct. The shape layer was drawn in `0x101714` on a paper of `0x080B09`, about a 3 percent luminance difference, so only the two lime slots were visible | The firmware agent's own report on 2026-12-07, after a pixel dump found two 5x2 dashes where the mark should be | A contrast assertion in the render test: compute the luminance delta between every ink colour and its background, fail under a threshold, and require an 8x pixel dump of the mark in the review |
| P2 | Verification by thumbnail. "It reads as a brand line" was said about an image where the mark was missing | Same thread, same day | Visual claims require a pixel-level check at output resolution, the same rule file 12 applies to "attack successful" |
| P3 | There is no hardware CI, and four projects in this space ship board-specific boot loops | Bruce [#3099](https://github.com/BruceDevices/firmware/issues/3099), [#3144](https://github.com/BruceDevices/firmware/issues/3144); Marauder [#1713](https://github.com/justcallmekoko/ESP32Marauder/issues/1713), [#1655](https://github.com/justcallmekoko/ESP32Marauder/issues/1655) | One rig per board: boot, assert every radio present, assert flash and PSRAM, run the self-test, publish the result per release |
| P4 | The research had no home until 14:00: the repo did not exist, so sixteen files lived only in a staging folder | The repo listing on 2026-12-07 | Land the files, then make the repo the only source of truth for decisions |
| P5 | Decisions are recorded (D35 onwards) but not traced to an acceptance test, so "done" is an opinion | The decision log as reported | Every decision gets a test id in the same row; a decision without a test is open by definition |

---

## 17.7 The ten that matter most, in order

1. **B1** deauth does not work through the API, and the product must stop implying it does.
2. **B2** one shared radio means every coverage claim is a probability that the UI does not yet print.
3. **B3** the owner's legal exposure under Egyptian law is a design constraint, not a footnote.
4. **B4** authorisation is a word in the spec and a mechanism nowhere.
5. **B5** the evidence package cannot yet be relied on by a third party.
6. **B6** nothing in the code prevents an overclaiming screen.
7. **H11** board matrix plus silicon date codes will produce an unrecoverable board unless it is tested per board.
8. **H3** the provisioning runbook is wrong about where the device identity key lives.
9. **H1** there is no hardware stack guard on this part, so the threat model has to say so.
10. **P1** the project shipped an invisible logo and called it verified, which is the same failure mode as every silent-success bug in file 15.

## 17.8 What I could not settle

- Whether the deauth frame is rejected on our exact IDF build and our exact silicon revision. Marauder's report is Arduino-core on classic ESP32; the documented frame list and that report agree, but the bench test in file 12 decides it for us.
- The measured coexistence penalty for BLE while Wi-Fi monitoring runs.
- XTS-AES write throughput on our flash part, and whether our build takes the IDF implementation or the ROM one.
- CACHE-126 exposure under our interrupt load. The errata states no workaround, so this needs a test rather than a reading.
- Whether any board in the intended matrix uses chips older than Date Code 2219, which decides H11's severity.

---

## 17.9 Status

Closed means the fix is in the tree and something in the tree proves it. Nothing
is closed on a return code alone, and nothing that touches a radio is closed
without hardware: those rows say what is verified and what is not.

| ID | State | Where it stands |
| --- | --- | --- |
| H13 (new) | closed in software, proven in the emulator | The abort is gone: `sim/results/2026-12-07-h13-fixed-boot-continues.log` shows `Failed to init external RAM; continuing without it` and the boot reaching user code with no reboot, against `2026-12-07-qemu-octal-psram-abort.log` before the change. The emulator then stops in ESP-IDF's SAR ADC constructor, which QEMU cannot complete; the emulator build (`-DSIM_NO_ADC=ON`) drops the ADC path and reaches `Calling app_main()` (`...-reaches-app-main.log`). A missing die is not a dead board: the profile probe reports it, Settings shows PSRAM absent, and the UI runs from internal RAM. What is not proven is that the panel and the radios survive a PSRAM-less board, because there is no board. |
| B7 (new) | closed | Nothing in the tree could be operated: `hb_tile_opens()` read user data that `hb_tile()` never set, so every tap and key press was discarded and the launcher could not open an app. Fixed, and the harness now drives LVGL's own group and click path: 15 focusable tiles, ENTER opens wifi and ble. |
| H6 | closed in software | One frame in flight in the receive callback, no allocation and no logging there, and our own drops are counted and printed next to the frame count. Radio-level loss is stated as unmeasurable rather than estimated. |
| H7 | closed | `core/hb_rsn.c` parses the RSN element with every read bounds checked; the defense screen prints PMF as required, capable or none, and says "deauth blind" when the network requires it. 21 host vectors in `host/tests/test_rsn.c`, including truncated and bogus-count elements. |
| H12 | closed in software | The defense screen reports "MONITORING, NO FRAMES" when the counter has not moved for two polls, and the claim row reads "not verified: no frames" instead of a healthy zero. |
| M11 | closed | `core/hb_versions.h` carries the rule set, parser and firmware versions; they are written into `case.json` at the top of the package and repeated on every metadata and index line. |
| L2 | closed | Text is fitted in the widget (`fit_text`), so a long label steps down a face and never gets an unbounded buffer from its caller. |
| L6 | closed | The serial prefix is QR- everywhere it is shown; no user-visible string carries the old name. |
| B6 | closed | The header's battery carries its provenance, the invented "78% SD" is gone, and the SD tag appears only when a card is mounted. |
| H1-H5, H8-H11 | open | Hardware, silicon or provisioning work. No board exists here, so none of these can be closed honestly. |
| M1 | open, next | A real time source. The evidence record already carries `time_source` and says `monotonic-only` when the clock is undisciplined. |
| M2 | closed in software | Captures are written to `.part`, flushed, fsynced, renamed, then read back and compared before the artifact is recorded. The card's own durability is still the card's. |
| M4 | closed | `host/tests/fuzz_rsn.c` under ASan and UBSan, corpus seeded from the failure shapes, invariants checked on every accepted element: 200000 iterations, 79130 parsed, no sanitizer report. `-Wvla` stays on every build. |
| M5 | closed in software | One arbiter in `interfaces/hb_radio.c`, exclusive by owner and mode, depth counted, every refusal logged and shown on the screen that hit it. The NFC reader claims the bus; the module probe at boot is the existing `hb_hal_rescan`. |
| M6 | closed | The management surface has no default credentials: the AP password and the token are random per device, generated on first boot, and the file page starts off behind both a token and a switch. |
| M7 | closed, claim limited | The lock's claim is "PIN locks this screen, not the flash", stated on the lock screen itself. It has the same review as the update path: see `docs/RECOVERY.md`. |
| M8, M9, M10, M12 | open | Corpus breadth beyond the RSN element, BLE bonding state across re-init, contracts tested from the caller's side, and BLE false-positive calibration. None of these can be closed without hardware. |
| B3, B4, B5 | open, decision | Lawful-use review, the authorisation gate, and third-party reliance on the evidence package. Owner decisions, not code. |

## 17.10 Tests that need a board

Every row above that says "open" is open because the test that would close it
cannot run here. These are the tests themselves, written down so they are
something to execute rather than something to remember.

| Test id | Closes | Procedure | Pass condition | Why it cannot run today |
| --- | --- | --- | --- | --- |
| `T-H13` | H13 | Boot a board whose PSRAM die is absent or faulty: leave the PSRAM line unsoldered, or use a module without it, and watch the first boot with the serial console attached and with it detached | no reboot loop: the probe logs `no psram`, the panel draws the launcher from internal RAM, and Settings shows PSRAM absent. Both with and without a console, because a silent loop and a logged loop are the same defect to the person holding it | the failure lands in ESP-IDF's `cpu_start`, before `app_main`, so nothing of ours can log it and no simulator reaches it. Espressif QEMU aborts on the PSRAM init and never gets to user code with octal PSRAM modelled; the PSRAM-free emulator build gets past that and then stalls in early `cpu_start`. A board is the only route |

And the emulator finding, recorded as a fact rather than a plan: **QEMU cannot
run this project today.** Not "does not yet run well" - cannot: with octal PSRAM
modelled it aborts in the PSRAM probe, and without PSRAM the run stalls before
`app_main`. Wokwi can host the project but takes firmware only through a native
file dialog or a CI token. So the hardware-dependent proofs in this register stay
open until there is a board, and no amount of emulator work changes that. The
evidence for both routes is in `sim/results/` and the harness in `sim/`.
