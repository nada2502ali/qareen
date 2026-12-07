# 2. Comparative teardown

Four families, one question each: how is it built, what does it get right, and where does it actually fail. The failure sections are the useful ones. Every entry is anchored to a primary source in the project's own tracker, its own docs, or a vendor advisory, with issue numbers and dates so it can be re-checked.

Repository metadata (language, description, last update) was read from the GitHub API on 2026-12-07.

---

## 2.1 Bruce

`BruceDevices/firmware`, C++, AGPL, described as "Predatory ESP32 Firmware", built with PlatformIO and an ESP32 board matrix wide enough to need its own wiki build guide ([repo](https://github.com/BruceDevices/firmware), [build docs](https://wiki.bruce.computer/development/building-from-source/)).

**What it gets right**

- It treats board support as a first-class problem: a web flasher, a per-board build environment, and a wiki that says which binary belongs to which device.
- It ships a web UI, a scripting layer, and a theme system, so the project feels like a product rather than a demo.
- Fixes arrive from the community as named pull requests with a root-cause explanation. The web UI hardening PR (#3165) is a good example: it explains that the upload buffer has no NUL terminator, that the chunk counter is never reset, and that the token generator used Arduino `random()` instead of `esp_random()`.

**Where it fails**

| Failure | Detail | Source |
| --- | --- | --- |
| Touch builds boot-loop on a stack overflow | T-Display-S3 Touch rebooted in a loop with `Stack canary watchpoint triggered (InputHandler)`: the input task's default 4096-byte stack was too small for the CST8XX touch path. Reported 2025-11-15, closed as stale without a fix, then re-opened as a fix PR adding `-DINPUT_HANDLER_TASK_STACK_SIZE=8192`. | [#3099](https://github.com/BruceDevices/firmware/issues/3099), [#3185](https://github.com/BruceDevices/firmware/pull/3185) |
| A whole chip family boot-loops on PSRAM errata | ESP32-C5 boards with 8 MB PSRAM loop about once per second, log a PSRAM init failure then `CPU_LOCKUP`, matching Espressif advisory AR2026-002. Reported 2026-11-25 against both Latest 1.17 and Beta. | [#3144](https://github.com/BruceDevices/firmware/issues/3144) |
| A radio is simply missing on a supported board | On LilyGO T-Embed CC1101 Plus the nRF24 reports "not found" on 1.14, 1.16.1 and 1.17 because the radio shares the TFT SPI bus. Not a regression: it never worked. | [#3148](https://github.com/BruceDevices/firmware/issues/3148) |
| Captures are silently truncated, and the decoder just says nothing | On classic ESP32 (no RMT RX DMA) the RF receive buffer is set to 64 symbols, so KeeLoq / DoorHan frames (about 78 symbols) are cut to 52 bits and dropped by the decoder with no error. | [#3157](https://github.com/BruceDevices/firmware/issues/3157) |
| Config is lost on a power event | `bruce.conf` on the SD card got wiped after setting the clock via NTP. | [#3103](https://github.com/BruceDevices/firmware/issues/3103) |
| Memory is a per-board gamble | Out-of-memory crashes and instability on boards without PSRAM, fixed by a heap-reduction PR. | [#3139](https://github.com/BruceDevices/firmware/pull/3139) |
| The web UI had unsafe handling of untrusted input | Upload buffer read past its end, upload state never reset, an unbounded retry loop when the SD card was missing or full, and a weak token generator. | [#3165](https://github.com/BruceDevices/firmware/pull/3165) |
| Devices do get bricked, and recovery is a hardware procedure | "Bricked a brand new M5 Stick C Plus", recovered by shorting G0 to GND while plugging in USB. Another report of a CYD dying after a flasher stall at 60%, closed by a maintainer as a USB cable problem. | [#1115](https://github.com/BruceDevices/firmware/issues/1115), [#506](https://github.com/BruceDevices/firmware/issues/506) |

**The transferable lesson**: Bruce's failures are the arithmetic of a wide board matrix. Every board multiplies the untested combinations of display, touch controller, shared SPI bus, PSRAM, and stack budget. If Qareen supports N boards, we need a test rig that boots each one and asserts the radios are present, or we will ship the same class of bug with a nicer UI.

---

## 2.2 ESP32 Marauder

`justcallmekoko/ESP32Marauder`, C++, "a suite of WiFi/Bluetooth offensive and defensive tools for the ESP32", with its own hardware line (BFFB / Marauder boards) and a per-board build and flash flow ([repo](https://github.com/justcallmekoko/ESP32Marauder)).

**What it gets right**

- It is the most operationally honest of the group about hardware identity: the Device Info screen reports the FCC ID of the fitted radio module, and the README is explicit that this identifies the module, not the enclosure ([README](https://github.com/justcallmekoko/ESP32Marauder)).
- It has an actively worked memory programme, not just bug reports: issues #1621 to #1627 lay out heap-churn reduction, ownership-swapped capture buffers, a bounded event ring for promiscuous callbacks, lazy menu allocation, and diagnostics that track the largest free block and minimum free heap. That is what a team looks like after being burned by OOM.
- It tracks regressions per release and promotes validated fixes to master (`Promote v1.21.1 to master`, `Promote validated v1.20.1 fixes to master`).

**Where it fails**

| Failure | Detail | Source |
| --- | --- | --- |
| SD-card update has no hardware binding | A feature request, still open, asks for a firmware validation header because "it is currently very easy for users to accidentally flash an incorrect `update.bin` variant via the local SD card menu", which produces a black screen and a soft brick, and on boards whose USB port is charge-only, recovery means opening the case and forcing a UART reflash. | [#1294](https://github.com/justcallmekoko/ESP32Marauder/issues/1294) |
| The bricking actually happened | A user put the latest `.bin` on the SD card as `update.bin`, ran SD-card update, got "update successful, rebooting", and the device never came back: lights on, screen black. | [#595](https://github.com/justcallmekoko/ESP32Marauder/issues/595) |
| A shipped board target boot-crashes | The Flipper Wi-Fi devboard (ESP32-S2) build loops on v1.19.2 and v1.21.0 with an identical program counter every cycle, after a full erase and hash-verified write. | [#1713](https://github.com/justcallmekoko/ESP32Marauder/issues/1713) |
| Another shipped target does not boot at all | Cardputer ADV black screen on 19.1 and 19.2, `StoreProhibited` on core 1, both from the launcher and from the web installer. | [#1655](https://github.com/justcallmekoko/ESP32Marauder/issues/1655) |
| A feature that crashes the device reliably | BLE Spam All panics with `InstrFetchProhibited`, `PC: 0x00000000`, reproducible with identical backtrace. | [#1688](https://github.com/justcallmekoko/ESP32Marauder/issues/1688) |
| Attack features that quietly do nothing on a new chip | On ESP32-C5, beacon spam puts a strong signal on the air with no SSIDs in the frames, and deauth against a 5 GHz AP has no effect, while receive works. | [#1694](https://github.com/justcallmekoko/ESP32Marauder/issues/1694) |
| A monitor feature that never gets data | CSI motion monitor calibrates to 100% and stays at 0 frames per second because the station join to a WPA2 AP fails. | [#1690](https://github.com/justcallmekoko/ESP32Marauder/issues/1690) |

**The transferable lesson**: two distinct problems. First, an update path without a hardware check turns a support question into a hardware repair. Second, "the feature ran" is not "the feature worked": beacon frames with empty SSIDs and a deauth that changes nothing are silent failures that a user will report as the tool being broken. Our apps need to assert effect, not just call the API.

---

## 2.3 Ghost ESP

`Spooks4576/Ghost_ESP`, C, "Ghost ESP is a ESP32 Firmware that Revolutionizes the way we use ESP32" ([repo](https://github.com/Spooks4576/Ghost_ESP)).

**Its status matters more than its code**: the repository is archived, and the README on the default branch reads "Ghost ESP Is Dead / Not coming back to it ever so it is now archived / feel free to fork this and work on it yourself". The GitHub page shows `Status: ARCHIVED`. A project in this exact space, with a large board matrix and a web UI, ended because its maintainer stopped.

**What it got right**

- A real troubleshooting wiki with sections for flashing problems, board-specific issues, display problems, and Evil Portal issues ([wiki](https://github.com/Spooks4576/Ghost_ESP/wiki/Troubleshooting)).
- Documentation as a separate site with a FAQ, install guide, and per-feature pages ([docs.ghostesp.net](https://docs.ghostesp.net/latest/getting-started/faq/)).

**Where it fails**

| Failure | Detail | Source |
| --- | --- | --- |
| Default credentials on the management interface | AP `GhostNet`, password `GhostNet`, and web interface authentication **off by default**; if enabled with `webauth on`, the default login is also `GhostNet` / `GhostNet`. | [GhostESP FAQ](https://docs.ghostesp.net/latest/getting-started/faq/) |
| Hardware that is on the supported list but not supported | On the BFFB, the microSD slot is not recognised and the web UI cannot upload; GPS and BLE are described as flaky. The reporter's diagnosis: the board only has `esp_generic`, so nothing knows about its SD wiring. | [#117](https://github.com/Spooks4576/Ghost_ESP/issues/117) |
| Crashes on specific devices with no detail | "BLE Crash on specific devices", closed with no body. | [#111](https://github.com/Spooks4576/Ghost_ESP/issues/111) |
| Flashing is a support category, not an edge case | A "[HELP] flashing problem" thread with a full boot log, and a wiki section devoted to it. | [#132](https://github.com/Spooks4576/Ghost_ESP/issues/132) |
| The build pipeline depends on one vendor service | The custom-build workflow had no access to Cloudflare R2 and failed. | [#150](https://github.com/Spooks4576/Ghost_ESP/issues/150) |
| One support channel | A user asks for a support channel other than Discord because they cannot register. | [#118](https://github.com/Spooks4576/Ghost_ESP/issues/118) |
| Board requests dominate the tracker | Of the 100 most recent issues read, the large majority are board-support requests, most closed by adding a target. | [issue list](https://github.com/Spooks4576/Ghost_ESP/issues) |

**The transferable lesson**: bus factor and default posture. One maintainer leaving ended the project, and the security default was "open AP, no auth". Both are decisions we can make deliberately now: a written maintainership plan with more than one person holding release keys, and network services that are off until the user turns them on.

---

## 2.4 The Flipper firmware line

Three codebases on one hardware platform: the official firmware (`flipperdevices/flipperzero-firmware`, C, "Flipper Zero firmware source code"), Momentum (`Next-Flip/Momentum-Firmware`, C, "Feature-rich, stable and customizable Flipper Firmware"), and Unleashed (`DarkFlippers/unleashed-firmware`, C). All three sit on Furi, the project's own core with FreeRTOS primitives; the Unleashed README lists `furi` as the OS-level core of the tree ([README](https://github.com/DarkFlippers/unleashed-firmware)).

### Official firmware

**What it gets right**

- A documented OTA pipeline: the main firmware loads an updater image into RAM, the updater reads an update manifest, handles the radio stack image on the second MCU core, validates and corrects option bytes, then writes and re-reads the `.dfu` ([developer.flipper.net OTA process](https://developer.flipper.net/flipperzero/doxygen/ota_updates.html)).
- A documented recovery path through the USB DFU bootloader that bypasses the OS, explicitly to minimise the risk of a failed update ([docs.flipper.net firmware recovery](https://docs.flipper.net/zero/basics/firmware-update/firmware-recovery)).
- A public tracker where memory-safety bugs in parsers get fixed with the reasoning attached, for example bounding a stack VLA by the tag's own 16-bit length field.

**Where it fails**

| Failure | Detail | Source |
| --- | --- | --- |
| Untrusted NFC input overflows a stack buffer | The Type 4 Tag CC-file reader declares a VLA sized by the tag's 16-bit CC length field before any bound check, overflowing the NFC worker thread's stack. Trigger: a malicious Type 4 tag. | [#4485](https://github.com/flipperdevices/flipperzero-firmware/issues/4485), fix PR [#4486](https://github.com/flipperdevices/flipperzero-firmware/issues/4486) |
| Silent data loss on the filesystem | With exFAT, files written past the first cluster of a fragmented directory ended up 0 bytes, from a FatFs R0.12c `n_frag` bug; fixed by applying upstream patches. | [#4464](https://github.com/flipperdevices/flipperzero-firmware/issues/4464), [#4477](https://github.com/flipperdevices/flipperzero-firmware/issues/4477) |
| Timestamps that are wrong by construction | `get_fattime()` writes whole seconds into FAT's 2-second field, so SD card file modification times are wrong; a second bug makes the RTC lose up to a second on every boot because `furi_hal_rtc_init()` re-enters init mode. | [#4543](https://github.com/flipperdevices/flipperzero-firmware/issues/4543), [#4544](https://github.com/flipperdevices/flipperzero-firmware/issues/4544) |
| Pairing keys lost across a radio reinit | BLE bonding keys were never persisted because the key-storage callback was not re-registered after a BleGlue rebuild. | [#4516](https://github.com/flipperdevices/flipperzero-firmware/issues/4516), fix [#4515](https://github.com/flipperdevices/flipperzero-firmware/issues/4515) |
| A service contract that crashes instead of degrading | An app that followed the expansion `disable()` contract still hit a `furi_check` crash when the service re-armed module detection. | [#4531](https://github.com/flipperdevices/flipperzero-firmware/issues/4531) |
| Transport state can brick the user's session | USB CLI input stays dead after a host session closes with data still in the endpoint: output works, keys are ignored until reboot. Storage CLI and RPC give up after 1 second if a file is open elsewhere. | [#4532](https://github.com/flipperdevices/flipperzero-firmware/issues/4532), [#4526](https://github.com/flipperdevices/flipperzero-firmware/issues/4526) |
| Out of memory on a read crashes instead of warning | Reading a tag under memory pressure crashes instead of showing a dialog. | [#4513](https://github.com/flipperdevices/flipperzero-firmware/issues/4513) |

Also worth noting what the OTA documentation does *not* claim: the updater checks integrity with CRC32. CRC32 is corruption detection. Authenticity has to come from somewhere else, and the doc does not say where.

### Momentum

**What it gets right**

- It ships features the official firmware does not, including a PIN lock and a large app ecosystem, and it keeps the mobile app working.
- Its tracker shows a security-conscious contributor base: bound card-controlled TLV lengths in the EMV poller, NFC parser crash fixes, and reviewers who close low-quality reports.

**Where it fails**

| Failure | Detail | Source |
| --- | --- | --- |
| A PIN lock bypass was reported | "The issue may allow someone with physical access to a Flipper Zero to bypass its PIN protection without performing a factory reset or losing stored data." The reporter asked for a private channel before publishing details. The issue is closed, and there is no public advisory or technical detail in the thread. A commit titled "fix: always autolock if pin set" exists in the Momentum lineage. | [#599](https://github.com/Next-Flip/Momentum-Firmware/issues/599), [commit](https://github.com/Joni-Lover/Momentum-Firmware/commit/1a9aca2d8c6e1c8625ea5200423844973621a696) |
| A file format is a memory-safety attack surface | A reproducible heap-buffer-overflow write in the EMV `.nfc` file loading path, reachable from an externally supplied Flipper NFC device file. The reporter had to open a public issue to ask where to report it privately. Still open. | [#553](https://github.com/Next-Flip/Momentum-Firmware/issues/553) |
| Saved captures get corrupted | `.sub` files are broken after transmit, randomly, about three over a month of use, which the reporter reproduced on MNTM-012. | [#564](https://github.com/Next-Flip/Momentum-Firmware/issues/564) |
| Sub-GHz runs out of memory on ordinary flows | OOM crashes on a fresh boot: open Sub-GHz, go to Read for a second, pick any RAW file, press Send. Multiple cases tracked in one issue, one regression since mntm-012. | [#567](https://github.com/Next-Flip/Momentum-Firmware/issues/567), [#555](https://github.com/Next-Flip/Momentum-Firmware/issues/555) |
| Crashes in the core radio paths | Bus fault writing a saved MIFARE Classic 1K dump; crash replaying a raw capture; crash emulating a file that does not exist from the mobile app. | [#598](https://github.com/Next-Flip/Momentum-Firmware/issues/598), [#593](https://github.com/Next-Flip/Momentum-Firmware/issues/593), [#592](https://github.com/Next-Flip/Momentum-Firmware/issues/592) |

**The transferable lesson**: a feature-rich fork accumulates exactly the bugs that a small team cannot afford: parsers for file formats that arrive from other people, and persistence writes that are not atomic. Also, a PIN lock is a security feature with a threat model (attacker has the device, the flash is not encrypted), and it deserves the same review as an OTA path.

### Unleashed

**What it gets right**

- The tracker reads like an engineering log: each fix names the root cause and the blast radius. That makes it the best free audit of Flipper's core available anywhere.
- It has unit tests and CI honesty issues: `Unit tests: report honestly, and build the suite in CI`, `fix the 6 test_subghz failures`, and a note that the JS test suite had no home after a refactor and lost coverage.
- A recovery wiki that steps from key combos to DFU, written for the person whose device is already stuck ([wiki.unleashedflip.com/start/recovery](https://wiki.unleashedflip.com/start/recovery)).

**Where it fails, in ways that matter to us**

| Failure | Detail | Source |
| --- | --- | --- |
| Allocator bugs in the core | `realloc()` copied only the old block and read past it; `calloc()` did not check `count * size` for overflow. Both in Furi. | [#1238](https://github.com/DarkFlippers/unleashed-firmware/issues/1238), [#1243](https://github.com/DarkFlippers/unleashed-firmware/issues/1243) |
| GUI buffer overflow | The TextInput draw callback wrote past its stack buffer, and a 256+ character text rendered as empty. | [#1234](https://github.com/DarkFlippers/unleashed-firmware/issues/1234), [#1239](https://github.com/DarkFlippers/unleashed-firmware/issues/1239) |
| A menu action rebooted the device | `ir universal` rebooted on any release build from a NULL dereference on an unregistered record name. | [#1201](https://github.com/DarkFlippers/unleashed-firmware/issues/1201), fix [#1211](https://github.com/DarkFlippers/unleashed-firmware/issues/1211) |
| The device can transmit something other than what the screen shows | With "Delete old signals when memory is full" enabled, Send could transmit a different signal than the one on screen. For a device that emits RF, this is a safety bug, not a UI bug. | [#1235](https://github.com/DarkFlippers/unleashed-firmware/issues/1235) |
| Emulation timing far from a real card | MIFARE Classic emulation replies 1.5 to 5 times later than a real card, which is why some readers reject it. | [#1252](https://github.com/DarkFlippers/unleashed-firmware/issues/1252) |
| Crash on a write path | NFC Magic crashed with `furi_check failed` writing to CUID cards on v093/v094. | [#1193](https://github.com/DarkFlippers/unleashed-firmware/issues/1193) |

**The transferable lesson**: two of these are directly about our product's integrity. A radio device must never transmit a frame that differs from the one the operator selected, and "memory full" must be a first-class state with a defined behaviour rather than a corruption path.

---

## 2.5 The common failure set

Grouping every failure above by cause gives the list we should design against. This is the table the rest of the dossier is built on.

| Failure class | Seen in | What it looks like in the field | Design response |
| --- | --- | --- | --- |
| Board matrix exceeds testing | Bruce, Marauder, Ghost | A supported board that boot-loops, has no radio, or has no SD card | Capability detection at boot, a boot self-test that fails loudly, and a hardware CI rig per board |
| Stack and heap budgets unmeasured | Bruce, Marauder, Momentum | Stack canary resets, OOM crashes on normal flows | Static stack analysis, a heap budget per feature, runtime high-water reporting |
| Untrusted parsers | Flipper (all three), Bruce, Momentum | Tag or file crashes the device, or worse | Length-capped parsers, no VLAs on untrusted sizes, fuzzing in CI |
| Update path without hardware binding or signature | Marauder | Update "succeeds", device never boots | Signed manifest with target id, A/B with fallback |
| Persistence writes are not atomic | Bruce, Momentum, Flipper | Config or capture files corrupted after a power event | Write to temp, fsync, rename; journal for case data |
| Time and filesystem correctness | Flipper | Evidence timestamps wrong; 0-byte files | Monotonic counter, RTC discipline, filesystem fault injection |
| Unsafe defaults | Ghost | Open AP with a known password | Off by default, per-device secret, forced change on first use |
| Bus factor one | Ghost | Project archived; users stranded | Two release-key holders, documented handover |
| Silent feature failure | Marauder | Attack "runs" but nothing on the air | Assert effect, report measured result, never claim success from a call returning |
| Radio resource contention | Bruce, Marauder | Radio "not found", shared SPI bus | One arbiter, exclusive claims, capability flags per board |
| Management interface as attack surface | Bruce, Ghost | Upload path, weak token, no auth | Treat the web UI as an internet-facing service: auth, CSRF, size limits, fuzz |
