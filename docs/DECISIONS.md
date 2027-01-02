# Step 5: decisions (each with its reason)

Two sets. Part A closes the review findings R1-R22. Part B closes the thirty findings from the
independent review of the specification, which the brief said to carry into the build.

---

## Part A - corrections adopted from the plan review

**D1 - LVGL lives in internal RAM, with a measured budget. (closes R1)**
Draw buffers go to PSRAM explicitly (`heap_caps_malloc(..., MALLOC_CAP_SPIRAM)`), widget objects
stay in internal RAM through plain `malloc`. Budget: 120 KB internal for LVGL after the launcher
is built. Boot logs internal free before and after UI init; exceeding the budget is a release
blocker, not a warning. Reason: reserving a fixed 512 KB PSRAM pool costs more than it saves at
this widget count, and PSRAM access for small objects is slower than internal SRAM.

**D2 - Snapshots are self-contained structs, copied under a mutex. (closes R2)**
No pointers cross the task boundary. Radio results are copied into fixed arrays (`hb_wifi_ap_t[24]`,
`hb_ble_dev_t[24]`) guarded by a mutex, with a sequence counter so the UI can tell it re-read the
same data. Only the UI task may call `lv_*`. Debug builds assert the calling task.

**D3 - The radio has an owner. (closes R3)**
`hb_hal_wifi_mode_acquire(owner_id, mode)` / `release(owner_id)`. Modes: `IDLE`, `SCAN`,
`MONITOR`. A second requester gets `HB_ERR_BUSY` and the app says "radio busy: Wi-Fi Lab". The
status bar shows the current mode. Reason: two apps fighting over promiscuous mode produces
silent garbage, which is worse than a refusal.

**D4 - Identification, not address matching. (closes R4)**
Each module has an identify procedure: PN532 firmware-version command with ACK parsing, BME280
chip-id register `0xD0`, SHT3x soft-reset plus status read, CC1101 `VERSION` register range
check. Anything that answers on the bus but fails identification is listed as
`unknown device at 0xNN` and no driver is offered.

**D5 - Wi-Fi reports a capability, not a constant `true`. (closes R5)**
`hb_hal_wifi_state()` returns `UNAVAILABLE`, `READY` or `BUSY`, and the launcher and Wi-Fi screen
print the state they actually have.

**D6 - OTA is local-file first. (closes R6)**
Phase 1 ships: two OTA slots, `esp_ota_mark_app_valid_cancel_rollback` after the launcher is
reached, version in Settings, and update from `/storage/firmware.bin` with a hash check. The
HTTPS path is implemented behind a URL and certificate the operator supplies, and is documented
as untested here. Reason: no update server exists, and inventing one would be a fake feature.

**D7 - "Hash-checked", not "signed". (closes R7)**
The word signed is reserved for a real signature (secure boot v2 or a detached ECDSA signature
verified before the slot is marked valid). Until then the UI says "hash checked".

**D8 - Evidence is real and minimal. (closes R8)**
`/storage/cases/CASE-0001/` with `metadata/manifest.json` and an append-only `index.jsonl`. Each
artifact records: name, bytes, SHA-256, source app, assessment id, monotonic time, wall time and
`time_synced`. The manifest is written after the hash, and the index line is appended last, so a
truncated write never claims a complete artifact.

**D9 - Four ranges per assessment. (closes R9)**
`hb_scope_t` holds up to four CIDRs; the gate accepts a target that matches any of them. Zero
ranges or a `/0` refuses the assessment.

**D10 - Time: SNTP plus monotonic. (closes R10)**
Scope expiry uses `esp_timer` (immune to clock changes). Wall clock comes from SNTP when Wi-Fi
associates; every evidence record carries whether the clock was synced at write time.

**D11 - Shell commands carry their own permission. (closes R11)**
The HB shell is an app with `SYS_ADMIN`, and each registered command declares a permission bit
checked at dispatch, logged with its result. No command reaches a HAL call the operator has not
granted.

**D12 - Renders state what is stubbed. (closes R12)**
The host harness compiles the real gate and theme code. Where a value is stubbed (hardware
presence, battery), the render carries a `HOST` marker in the status bar and the caption in
`docs/screens/README.md` says exactly which values are synthetic. Reason: a render is evidence
only if it cannot show something the device cannot do silently.

**D13 - Warning policy. (closes R13)**
`-Wall -Wextra -Werror` on `main/` only. LVGL is a vendored component with its own flags. The
build report states which target was clean.

**D14 - Non-blocking scans. (closes R14)**
`esp_wifi_scan_start(&cfg, false)` plus an event handler that sets a done flag; the worker waits
on a semaphore with a timeout and is subscribed to the task watchdog. Cancel path releases the
radio mode and returns.

**D15 - Buffered logging. (closes R15)**
2 KB buffer, flush every 2 s or 32 lines, rotate at 256 KB, one writer task. Never from a radio
callback.

**D16 - RAM gauge shows internal memory. (closes R16)**
Settings shows internal free/total and PSRAM free/total separately; the launcher gauge shows
internal use, because that is the one that kills the device.

**D17 - Crash policy. (closes R17)**
Restart once automatically; on a second crash mark `FAILED`, raise a notification, and leave it
stopped. An app that was capturing is never silently restarted.

**D18 - Reduced motion is a real setting. (closes R18)**
`cfg:motion` (full/reduced) read by the page transition; reduced sets durations to 0. A render
proves it.

**D19 - Repository route. (closes R19)**
Private repo on the Qareen repository, pushed over SSH with a deploy key scoped to that single repo and
granted write access. The key is generated here, the public half is added to the repo, the
private half never leaves this machine, and `docs/REPO.md` records the fingerprint, what it can
do, and the two clicks that remove it. No account-level token, ever.

**D20 - Licence. (closes R20)**
MIT for our code. No AGPL text is copied from Bruce. MIT-licensed ideas borrowed from Marauder
are credited in `NOTICE`. Reason: MIT keeps every option open for the owner, including a later
choice to publish under something else, and we are not linking any AGPL code.

*Superseded 2026-12-10: the licence of record is Apache License 2.0. The reason is the one this
decision gave for MIT - it keeps every option open, including publishing under something else -
and Apache-2.0 adds the patent grant and the change notice that a firmware people flash should
carry. The text above stays as it was written; `LICENSE` is the licence that applies.*

**D21 - "Working" is defined per app. (closes R21)**
`docs/PHASES.md` lists, for each application, the no-hardware behaviour and the
hardware-present behaviour. An app counts as working only when both branches exist.

**D22 - One command to check everything. (closes R22)**
`tools/check.sh`: build for esp32s3, host unit tests, render generation, and the honesty audit
(no `esp_` includes under `ui/` or `apps/`, no `malloc` in radio callbacks). Its output is what
gets reported.

---

## Part B - decisions carried from the specification review

**D23 - No simulation mode in the product.** (spec review 19)
The owner removed it. There is no code path that fabricates scan results, device lists or sensor
readings. Where hardware is absent the UI says "not present". The only synthetic data in the
project lives in the host render harness, which is not part of the firmware.

**D24 - Power and thermal are documented, not guessed.** (spec review 1)
`docs/HARDWARE.md` carries the budget for the reference build: S3 at 240 MHz, panel backlight,
CC1101, PN532, SD. The firmware reports die temperature and battery voltage and warns at
thresholds; the enclosure and battery sizing stay an open hardware task, stated as such.

**D25 - Capability matrix instead of promises.** (spec review 5)
`docs/PHASES.md` has a capability table: what the internal radio does, what needs a module, what
is impossible without one. Screens follow the table.

**D26 - Monitor mode requires a decision we did not need to make yet.** (spec review 8)
On the S3 the promiscuous monitor works natively, so the Pi 5 kernel/Nexmon fork question is
parked until the Pi target exists. Recorded here so it is not rediscovered later.

**D27 - Board detection with a safe default.** (spec review 18)
Unknown board -> `core-s3` profile: no transmit, no module assumed, detection re-runnable from
Settings.

**D28 - Terminal honesty.** (spec review 13)
The shell is an app, permission-gated per command, logged. There is no root shell in the
product, and the documentation says the shell is not an escalation path because there is nothing
to escalate to on a microcontroller.

**D29 - Plugins are not in this phase, and the reason is recorded.** (spec review 14)
In-process "least privilege" plugins are impossible on bare metal without an MPU-backed
sandbox; claiming them would be a lie. The manifest shape is defined now so the later sandbox
has a contract to enforce.

**D30 - RF transmit is absent by construction.** (spec review 11)
No transmit code exists for Sub-GHz, NFC write or IR. The HAL exposes receive paths only. This
is a build-time absence, not a runtime flag.

Correction, Dec 21: the IR half of that sentence stopped being true when the emitter path
landed. `hb_hal_ir_send_nec()` builds a pulse train and asks the gate for `HB_EFFECT_IR_TX`,
so the tree does carry one transmit path; it ends in `HB_ERR_NO_HW` on every board because
`hb_hal_ir_present()` is false and no board declares a driver for the part. So the accurate
sentence is: Sub-GHz and NFC write have no transmit code at all, the radio never transmits,
and IR has a path with no driver behind it. The device transmits in IR and does not transmit
radio, and any row or document that reads as "this device never transmits" is wrong in one
direction or the other.

**D31 - Defensive monitoring is receive-only and always on.** (spec review 20)
Deauth/disassoc counters and beacon-SSID inventory come from passive frames. The screen states
that it only reports what the radio hears, and the counters reset on radio mode change.

**D32 - Pi 5 target is a later port, not a fork.** (spec review 22)
`core/` and `ui/` contain no `esp_*` includes, so a Linux build of the same services is possible.
The HAL is the only thing that changes.

**D33 - Every number the UI shows comes from a call that can fail.** (spec review 30)
If the call fails, the UI shows the failure. There is no default value that looks like a reading.

## Board profiles and real panels

**D34. One firmware per board profile, confirmed by probe, never guessed.**
ESP32-S3 has no board ID EEPROM, so "auto-detect the board" cannot be honest on
this silicon. The profile is chosen at build time (`main/Kconfig.projbuild`) and
carries the panel bus, resolution, orientation, pin map, input type and the
peripherals the board claims. At boot the firmware probes what the profile
claims (CC1101 VERSION register, PN532 at 0x24) and, if any probeable claim does
not answer, drops to the `safe-s3` profile: no radios, no panel claims, serial
log only, `hb_hal_board()->known == false`. Only radios are in the probe mask;
a missing SD card or antenna is not a board defect and must not demote a board.
Panels are real esp_lcd drivers: ST7789 over SPI for T-Embed CC1101, T-Deck and
Cardputer, ST7789 over 8-bit Intel 8080 parallel for T-Display S3. A board is
listed as supported only when its input driver exists and its boot self-test
passes on hardware; today none of the four is in that state.

## Research findings folded into the build

Phase 1 findings marked `[CHANGES-PLAN]` in `docs/RESEARCH/` (10 in
01-security-foundations, 14 in 04-lessons). Each becomes a decision below; where
one contradicts code already written, the code changes, not the finding.

**D35. Signed update chain, no unsigned path - the release target, not unit one.** Secure Boot v2 (RSA-3072 PSS
SHA-256, public key digest in an eFuse slot with revocation bits) plus a
separately signed manifest (ECDSA P-256 over SHA-256) carrying hw_target, image
hash, version, min_secure_version, rollback_counter, min_bootloader and key_id.
hw_target is checked before any flash write. The SD update path goes through the
same verifier; there is no "just flash this .bin" route.

**This is the release target, not the state of the first unit.** It applies to a unit only once three things exist,
and none of them exists today: a signer (item 14 - nothing in the tree can sign), an over-the-air update path (release
mode leaves no other way to put an image on the unit), and a recorded key ceremony (where the signing key lives, who
holds the spare digests, what is written down at provisioning). D130 records the decision for unit one.

**D36. A/B with health check for rollback; eFuse secure_version reserved for
security fixes.** CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE gives unlimited rollback
with a health check. The 16-bit secure_version counter is treated as a lifetime
budget of 16 steps and only burned for security fixes.

**D37. The terminal is an operator tool with logged elevation.** It is not a
route around app permissions; every elevation is written to the evidence log
with the operator's confirmation.

**D38. Plugins are processes, not modules.** Separate UID/context, hardware only
through a broker; nothing a plugin does inherits the UI's permissions.

**D39. Every external parser is a hardened, pure function of bytes.** Length
caps, no VLA sized by attacker data, NFC tags, .nfc files, images and configs all
go through the same loader, and a fuzz target lands in CI before an app ships.

**D40. Transmit takes an immutable pinned frame handle.** Nothing may transmit a
frame other than the one shown on screen; the UI cannot mutate a frame between
selection and transmit.

**D41. Evidence records are a hash chain with a recorded time source.** Canonical
CBOR records, h_i = SHA-256(h_{i-1} || record), head signed with the device key,
export carries the public key and a verification script. Each record carries a
monotonic counter, boot id and an explicit time-source field; filesystem
timestamps are never trusted. Hash chain rather than Merkle, on purpose.

**D42. One key per device, in eFuse, public half recorded at provisioning - at release, not on unit one.**
No fleet-wide secret anywhere in the firmware; revocation happens at the server. The eFuse half of this decision
begins with the first unit that goes through the D35 ceremony; until then the device key is the one the tree holds
and no fuse is burned (D130).

**D43. Every radio feature reports a measured result.** Frames observed, frames
acknowledged, effect confirmed. A feature refuses to print "done" when it only
called an API.

**D44. Remote interfaces are off by default and secret by default.** Per-device
secret shown on screen, fuzzed like any other input path.

**D45. Deauth refuses to run on PMF/WPA3 networks before transmitting.**
Credential capture stays excluded from the codebase entirely.

**D46. Detection claims follow the five-rung ladder.** Rungs 1-3 print as facts,
rung 4 prints as "consistent with", rung 5 is never printed. Each detection
carries its false positives and false negatives in the claim register, and the
honest-limit strings are specified verbatim.

**D47. Build gates on now.** -Wvla -Werror, -fstack-protector-strong,
CONFIG_COMPILER_STACK_CHECK_MODE_STRONG, CONFIG_FREERTOS_WATCHPOINT_END_OF_STACK.

**D48. Evidence package contents are specified, including the one-page method
statement.** A finding that cannot be re-derived from the package does not stand.

**D49. Release signing needs two key holders; the build must be reproducible from
a public recipe.** Recovery must not depend on a single vendor tool.

**D50. Cap the v1 board list deliberately and give each board a boot self-test.**
A wide matrix is how projects ship boot loops on supported hardware.

**D51. Detect capability, do not trust the board name.** Every feature asks the
HAL what answered, not what the profile says the board should have.

**D52. Every write that matters is atomic.** Config, scope records and evidence
files write to a temp file, fsync, rename.

**D53. Secure Boot and flash encryption change the flashing and recovery story.**
Both kill the ROM USB-OTG DFU path, and after Secure Boot eFuses can no longer be
read-protected by default, so keys are burned and protected first. docs/FLASHING.md
and docs/REPO.md must state this, and the provisioning flow is a nine-stage fuse
order with a documented response for a database write failing after fusing and for
power loss mid-burn.

## Open, not yet decided

Six `[verify]` items from phase 2 need the primary source before they become
load-bearing, and are not answered yet: ECDSA support for Secure Boot v2 on
ESP32-S3 in our IDF version and its Kconfig symbol; DS peripheral key size and
slot count from the TRM; mbedTLS EdDSA availability; XTS-AES-256 write throughput
on our flash part; the exact hardware stack-guard Kconfig name; and the
anti-rollback ladder numbers, which must be agreed before the first production
burn.

## Deception, authorisation and the legal frame

**D54. Seven techniques are refused outright, and the refusal is the absence of code.** Credential-capturing portals, deauth, phishing templates, impersonating a real named person, SMS or email pretexts, hardware implants as a product feature, and masquerading to get a person to hand something over. Two are lab-only and must stay visibly labelled: a broadcast-only decoy SSID with no login surface and no forwarding, and relay or replay using test credentials only. Audit of the current tree: no deauth transmit, no evil-twin or portal, no template, no pretext or impersonation path, no implant. The Wi-Fi HAL is receive-only (promiscuous callback, no esp_wifi_80211_tx anywhere), the Sub-GHz HAL has no transmit call at all, and the Defense Center only counts deauth and disassoc frames it hears. IR transmit exists in the HAL behind HB_PERM_RF_TX, which defaults off, and no app enables it yet.

**D55. Authorisation is structural, not a UI guardrail.** Every offensive app needs a confirmed scope and a one-shot confirmation, and hb_app_launch() now writes an authorisation record (app id, scope, confirmed flag) to the evidence trail before the app starts, so a launch with no record cannot happen. This follows the Egypt-specific reading of Law 175/2018 (Article 24 on fake sites and accounts attributed to a real person, Article 22 on possessing or developing the tools where they are used for an offence, Article 15 on scope creep). The research is explicit that it is not legal advice and that the Arabic text governs; a lawyer has to confirm the article numbers. Until then this is a design constraint, and no user-facing string carries a legal conclusion.

## Platform facts that decided the crypto

**D56. Signature schemes are forced by the part.** Secure Boot v2 on ESP32-S3 is RSA-PSS 3072 with SHA-256 only (soc_caps.h declares SOC_SECURE_BOOT_V2_RSA and no ECC variant), so the boot chain is RSA-PSS. The manifest is signed ECDSA P-256 over SHA-256 in software, because the manifest is small and verified once per boot and there is no ECDSA accelerator on this part. The evidence chain head is RSA-PSS SHA-256, which is what the DS peripheral can produce. The DS private key parameters are not in eFuse: they are an AES-encrypted blob in flash whose key derives from a 256-bit HMAC eFuse key, so the blob needs its own partition that survives reflash and OTA.

**D57. eFuse budget, written down so nobody plans a fifth use.** One digest block for the Secure Boot key, two blocks for XTS-AES-256 flash encryption, one block for the DS HMAC key. Four of six used, two spare, and one of the spare is what a Secure Boot key rotation needs. Block 9 cannot take the XTS purpose because of SOC_EFUSE_BLOCK9_KEY_PURPOSE_QUIRK.

**D58. The chain head signature covers SHA-256(head).** The DS peripheral signs a padded hash, not arbitrary-length data, so the software verifier hashes the head before verifying. This was a real bug the host tests caught: signing the head and verifying it failed until the verifier hashed it.

**D59. Anti-rollback is a lifetime budget of 16.** The secure-version field is 16 bits on this part and can be shrunk but never widened, so it is reserved for security fixes only; ordinary rollback is A/B app rollback with a health check. A partition table used with anti-rollback may not contain factory or test subtypes, which also removes "erase otadata to fall back to factory" from the recovery story. What happens when the sixteenth increment is used is undocumented and treated as inference.

**D60. No hardware stack guard on this part.** CONFIG_ESP_SYSTEM_HW_STACK_GUARD depends on a SoC capability ESP32-S3 does not declare, so it stays off and no doc claims parity with parts that have it. We get the canary plus CONFIG_FREERTOS_WATCHPOINT_END_OF_STACK in development builds.

**D61. Marker accounting.** All 24 [CHANGES-PLAN] markers are in 04-lessons.md; 01-security-foundations.md carries none. They became D35-D53 (19 decisions) because five markers conclude the same change as a neighbour: L2, L3 and L4 are one update-chain decision (D35/D36), and L35 and L36 are one decision about the terminal and plugin isolation (D37/D38). No marker was dropped; the grouping is why the counts differ.

**D62. Licence rule: read the reference firmware, never paste it.** Verified from each repository's own LICENSE file: Bruce is AGPL-3.0, the Flipper firmware is GPL-3.0, ESP32 Marauder is MIT and Ghost ESP is MIT. Strong copyleft means a distributed firmware that contains their code must publish its own complete source under the same licence, so a private repository plus a shipped binary is not compliant with Bruce or Flipper. We therefore reimplement behaviour in our own code for all four, credit the MIT projects in NOTICE, and treat any pasted source file from them as a defect. The full table and its reasoning live in docs/REPO.md.

**D63. No claim of deauth transmit, and no quiet growth of the capability.** esp_wifi_80211_tx is documented at IDF v5.5.6 for beacon, probe request, probe response, action and non-QoS data frames; deauthentication and disassociation are not on that list. Projects that send them either have a driver accepting more than documented or patch the stack, which is an unproven bench test. Nothing in our code, docs or UI states or implies that we can transmit deauth, hb_hal_wifi.c carries the refusal as a comment where the capability would otherwise grow, and the feature stays refused under file 11 regardless of what a bench test later shows.

**D64. One 2.4 GHz module, said out loud.** Wi-Fi and BLE share the S3 radio in time slices, so no screen may imply both are covered continuously. The status bar names whichever one holds the radio right now, taken from the single radio owner, and an app that runs one while the other is busy says which has it.

**D65. Detection claims are graded, and coverage is a stated limit.** One rule is low ("possible"), two independent rules are medium ("consistent with"), and only a fact rule may print as a fact ("observed"). The Defense Center shows its own arithmetic: 13 channels at a 400 ms dwell is a 5.2 s sweep, so a one-second burst is heard in roughly 27 percent of sweeps. Thresholds are calibrated against real captures before any of them is called a detection rule.

**D66. A device clock is not evidence of when something happened.** Evidence records carry an explicit time_source ("rtc" or "monotonic-only") and an anchor field that v1 leaves "none"; an unanchored record is never described as timestamped in the UI or the docs. The export carries the anchor slot so an RFC 3161 timestamp can fill it later without changing the format.

**D67. Authorisation is a token enforced against radio parameters.** The target shape is a signed token carrying scope, frequencies, frame classes, window, contact and expiry, checked against the actual radio parameters rather than a UI flag, with the privileged broker holding only the capability it needs and identified by its peer credentials. On the ESP32 the mechanism differs but the shape does not: scope and confirmation are already checked at launch and recorded, and the token replaces the flag as the single source of truth when the transmit paths land. Running the UI with full privilege for convenience would delete the model.

## D68. Spleen faces are converted from OTF, and `hb_faces` carries measured metrics

`lv_font_conv` refuses BDF input ("Unsupported OpenType signature"), so the six
reference faces were converted from the Spleen 2.1.0 OpenType outlines at bpp 1,
range 0x20-0x7E plus 0xB7. The design's nominal grid and the converted objects do
not agree, and the measured objects are what `hb_faces[]` carries.

What LVGL draws in the shipped firmware is not these: it is LVGL's own Montserrat
tables, chosen in `hb_theme.c`. The converted Spleen objects are reference work
and never entered the tree, so this table is a record of measurement, not of the
face on the glass (Q332):

| design face | nominal cell_h / advance | measured cell_h / advance |
|---|---|---|
| 5x8  | 8 / 5   | 10 / 5 |
| 6x12 | 12 / 6  | 12 / 6 |
| 8x16 | 16 / 8  | 14 / 8 |
| 12x24| 24 / 12 | 23 / 12 |
| 16x32| 32 / 16 | 30 / 16 |
| 32x64| 64 / 32 | 60 / 32 |

`hb_faces[]` in `docs/UI/firmware/hb_theme.h` now carries the measured column,
and `hb_font_for_cell()` in `main/ui/hb_theme.c` switches on it. Text placement
reads the font's own line_height, never the nominal number.

**Known deviation.** Spleen ships no 5x8 outline in any release (5x8 exists only
as BDF/dfont). The micro face is the 8x16 outline rasterised at 10 px: 10 px cell,
5 px advance. At 8 px the glyph boxes came out 5 px wide on a 4 px advance and
the text overlapped on screen, which is why 10 px is the size used. Accepted for now; revisit only if micro text is unreadable on a
real panel. A BDF-to-LVGL converter is a day of work for one corner face.

## D69. The project is Qareen

Renamed from the old working name at the user's request. Every user-visible
string, doc, config key and the build artifact changed: `qareen.bin`, firmware
name string, wordmark, README, NOTICE, partitions, Kconfig. The `HB_` prefix on
C identifiers and file names is unchanged: it is a code prefix, not a product
string, and renaming 60 files and every symbol would be a large mechanical diff
with no user-visible benefit. Flagged rather than assumed.

## D70. Icons are 1 bpp pixel grids, not scaled LVGL primitives

The old set was drawn with `lv_arc_create` / `lv_line_create` / `lv_obj_create`
at call-site sizes of 15 to 64 px, with stroke width `size/11` and line points
authored for a 20 px box then scaled by `lv_obj_set_style_transform_scale`. At
15-22 px that arithmetic collapses: a Wi-Fi arc of radius 3-5 px with a 2 px
stroke is a blob, and transform scaling scales the stroke too. A second,
unused 8x8 table in `hb_design_icons.h` was dead data.

Replaced by `tools/gen_icons.py`, which draws every icon with integer
primitives on one grid, one stroke weight, no antialiasing, and emits
`main/ui/hb_icons_px.h`. `hb_icon()` blits it at 1x or 2x only, as horizontal
pixel runs through `lv_draw_rect` in a `LV_EVENT_DRAW_MAIN` handler. 24x24 for
the app grid and headers, 16x16 redrawn for the nav row, 2x for the boot mark.
Contact sheet: `docs/screens/signal/icons-contact-sheet.png`.

## D71. The mark is a ghost, drawn as two layers

Dark silhouette (`fill`) plus hairline lime edge, eyes and scythe (`edge`),
emitted to `main/ui/hb_logo_px.h` at 16, 24 and 32 (64 is the 32 grid at 2x).
The silhouette is paper-dark on a near-black ground, so the hairline is what
makes it exist at all. Known weak point: at 16 px the scythe is a stub and the
ghost carries the mark alone.

## D72. The mark is a swappable slot

The ghost is not final: the user asked for a more professional mark and is
choosing between directions. So the mark lives behind one function,
`hb_logo(parent, size, fill, edge)` in `main/ui/hb_widgets.c`, which reads
`main/ui/hb_logo_px.h` (generated by `tools/gen_icons.py`). Swapping the mark
means replacing that one generated header. Intro stage 1 and the status-bar
brand slot both call the function, so no call site changes when the mark does.
The walkthrough video has to be re-encoded after the swap because stage 1 shows
the mark.

## D73. The intro mark has its own scale

HB_INTRO_MARK_PX was the readout face cell height, which gave 23 px at 800x480
and left the mark doing no work on the panel. It is now a per-class table:
16 / 24 / 32 / 56 for S / M / L / XL. The blitter takes the nearest grid at 1x
and the 32 grid at 2x above 48, so L draws 32 px and XL draws 64 px, both with
a one-pixel stroke. The boot lockup stays top-left; only the size changed.

## D74. Spam and flooding are refused, not gated

Four things were open after the refusal list: beacon / SSID flood, probe request
flood, association or authentication flood, and message-level spam over SMS or
email. None of them is built. The register now carries them as C22 to C25, all
REFUSED, so no screen can present any of them as a capability.

The reason is not squeamishness about offensive tooling. It is that a scope
cannot bound these acts. A deauth frame is one frame at one named BSSID inside a
CIDR and a time window, which is a thing a signed authorisation can describe. A
flood is continuous airtime on a shared channel: every device in range is
affected whether or not its owner consented, and the emission is easy to locate
by signal strength. File 11 art. 21 covers disrupting, degrading, jamming or
obstructing a network, and that is what a flood is, so this sits with deauth and
jamming rather than with the gated tools.

Message spam has two further reasons: the board has no cellular modem and no
SIM, and the tree has no mail transport, so it cannot be built here at all; and
file 11 line 87 refuses SMS, email and messaging pretexts because the deception
is aimed at people who did not consent, with art. 24 making a fake email
attributed to a person an offence on its own terms.

The authorisation model in file 14 would need scope.frame_classes, scope.bssids
and scope.frequencies before any transmit could be bounded, and hb_scope today
carries a CIDR and a time window only. That work is not a route to shipping a
flood; it is what a bounded single-frame test would need, and it stays designed
only.

File 07 A3 said to ship a beacon flood behind a lab gate. That line is
superseded and now says so in place, because it contradicted 07 section 7.4 and
12.5.


## D75. Missing external RAM is a degraded device, not a dead one

ESP-IDF aborts inside `cpu_start` when the octal PSRAM it was built for does
not answer, and that is before `app_main`, so nothing of ours runs: no board
profile probe, no safe-profile fallback, no screen, no log line. The emulator
run found it (register H13).

The options were a pre-init check and `CONFIG_SPIRAM_IGNORE_NOTFOUND`. There is
no honest pre-init check: the abort is in IDF's own startup path, before any
code of ours, so "check first" would mean patching the toolchain or the
bootloader for a condition the app cannot see. `CONFIG_SPIRAM_IGNORE_NOTFOUND`
is the mechanism the vendor provides for exactly this case, so it is the one
used.

The cost is real and it is paid at compile time: with that option set, Wi-Fi
and LWIP buffers fall back to the sizes used when PSRAM is disabled, and
`SPIRAM_TRY_ALLOCATE_WIFI_LWIP` stops working, on every board, whether or not
the PSRAM answers. That is the trade: a board that boots and says what it is
missing, instead of a board that reboots forever in silence. It is recorded on
the register row rather than buried here.

What the device does without PSRAM: the draw buffers are requested from
external RAM and fall back to internal RAM, the probe logs `no psram`, Settings
shows PSRAM absent in warn colour, and the rest of the system runs. The safe
profile is not forced, because the safe profile is a screenless device, and a
screenless device is a worse answer than a device that tells you what failed.

## D76. Deauth is gated later, and refused until then

The owner's decision of 2026-12-07: the project is open source, nothing is
sold, and it ships with a lawful-use statement (`docs/LAWFUL-USE.md`). On that
basis deauthentication moves from refused to gated, meaning it sits behind the
signed scope token with the network, the window and a confirmation, and it
cannot transmit without one.

It is not built, not proven, and the register keeps it REFUSED until the token
mechanism exists. The bench test still decides whether the call works at all on
this IDF (register B1). Credential capture and impersonation stay refused; that
line does not move with the framing.

## D77. The emulator build drops the ADC, and only the emulator build

QEMU's esp32s3 machine never sets the SAR done bit, so ESP-IDF's ADC
self-calibration constructor spins before `app_main` and the emulator cannot
reach our code at all. `-DSIM_NO_ADC=ON` compiles the battery and die
temperature paths out so the constructor is not linked in.

This is a testing route, not a product mode. The shipped image measures both,
the emulator has neither, and nothing built with that flag is ever flashed. The
same reasoning as the host renderer: a harness that lies about what it is
measuring is worse than no harness.

## D78. The menu is built from what the board proves it has

The launcher will not draw an app whose hardware is not there. The active board
profile is the only source of truth: it carries the panel, the input kind and
the device mask, the boot probe confirms the devices it claims, and the app
list is filtered from that. Absent hardware means the tile does not exist, not
that it is drawn greyed out: a greyed tile is a promise the board cannot keep
and a question the operator has to answer every time they look at it.

The filter lives in one table, app id to required capability, so the mapping is
reviewable in one place instead of being scattered through sixteen
registrations. Where an app exists for a reason on a board that lacks the
hardware (an NFC screen on a board with no reader), the screen it opens prints
the reason and names the missing device; that is a deliberate exception and it
is the only one.

Board profiles for group 1: T-Deck, T-Display S3, T-Watch S3, Cardputer, and the
generic ESP32-S3 safe profile. The ESP32 boards (T-Beam, LoRa32) wait until the
ESP32 target builds and renders clean, because the register never lists a board
whose own target has not been built.

A profile read from a vendor schematic is UNVERIFIED until a probe on that board
confirms its peripherals, in the same vocabulary as every claim in the project.
A profile never lists a sensor it has not read.

## D79. Station mode is a posture change, and it waits for the owner

Rogue DHCP and ARP-spoof detection require the device to join a network as a
station. That is not a feature flag: the device stops being a listener and
becomes a participant with an address, and the evidence story changes from
"frames I heard" to "traffic I was part of". It needs its own claim rows, its
own wording, and the owner's decision about the posture.

Not built until he answers. The other eight extras do not depend on it and do
not wait.

## D80. A board is a manifest entry plus one interface file

The board list stops being three LilyGO panels and becomes whatever declares
itself in a manifest. The firmware reads panel, pins, buses, devices, input model
and power from that file; the capability layer turns the declared devices into app
availability, so a board with no CC1101 says so without a compile-time switch.

Sub-GHz over CC1101, NRF24, NFC, IR and GPS are declared as bus plus device, in
the same file, and each needs a HAL interface, a host-side fake and a claim row.

The porting contract is written down and is testable: if a new board needs a
change anywhere outside its manifest and its interface file, the abstraction is
the defect.

Tier order: our own class of ESP32-S3 handhelds first, then keyboard and encoder
boards, then external radios once the arbiter and the manifest are real. The
census is Launcher's public device manifest, 79 builds across 9 vendors.

Verification gains a second honest tier. The harness can run the firmware against
a simulated HAL and diff frames against golden references, which proves that a
screen renders and that a flow runs; it can never prove hardware. The register
therefore needs SIMULATED below HARDWARE-PROVEN, and the collision this creates
with the current UNVERIFIED state is written up in BOARD-PROFILES.md rather than
resolved by assumption.

## Boot trust is verify first, then fall back

Recorded from the Flipper One sheet, whose recovery path is robust and whose
trust path is not: the mirror of our problem, since we have a manifest that is
implemented and not wired, so a failed check today could leave a blank panel.

The shape we build to, when boot verification is wired: the manifest check runs
first, and any outcome other than a verified manifest lands the device in a
defined recovery state that draws something readable and offers a way back.
Three outcomes, three distinct screens, none of them blank and none of them
looking like a pass:

- **verified**: the manifest names this board and its signature checks out.
- **absent**: no manifest present. The honest state for a board flashed from
  source, and it must say so rather than borrow the verified path's colour.
- **refused**: present and wrong, naming the reason the verifier gave.

A device that refuses to boot on a bad manifest is a brick with a bootloader. A
device that boots anyway while saying nothing is the defect we are fixing. The
recovery state is the third option and the only one we ship.

## When the manifest check moves ahead of the boot animation

Recorded as a condition, not a preference, because the order is only correct
while nothing acts on the answer.

Today the recovery page is drawn after the boot animation. Nothing reads the
boot-trust state except the page itself, so nothing can act on an unverified
image before the page appears, and the animation costs nothing.

The first radio, storage writer or network service that consults the state
changes that. At the moment such a component can act, the check moves ahead of
the animation and the page is drawn before those components initialise. The test
is mechanical: grep the tree for readers of hb_boot_trust_state(). One reader is
the page; two readers mean the order is already wrong.

## The recovery page has no timeout and no footer

No countdown. A page that disappears before it is read is worse than a page that
waits, and every state says "any key opens the launcher", so nobody is stuck.

No footer either, on this pass. The polish was worth trying only if the board
name and firmware version fit whole on every board including the 240x135
Cardputer. They do not: the refused state already fills that panel from y=6 to
y=127 of 135, and a footer needs a further 14 px. Shrinking the body text to buy
the room is the one trade the page must not make, so the footer is dropped and
the state, the meaning and the next step keep their size.

## D81. One gate, and the register outranks everything behind it

Every effect that reaches outside the device asks `hb_gate_check()` and nothing
else. The four facts it reads are the ones the product already publishes: the
register's decision for the class, the boot-trust state of the running image, a
confirmed assessment scope, and the operator's granted capability bits.

The order is fixed and tested: register, then image, then scope, then the bit.
The register first means a class the product refuses is refused on a fully
authorised device, so the refusal line is a property of the build rather than of
the operator's discipline. The app launch path asks this gate instead of reading
the scope itself; two checks in two places drift, and the drift is always
permissive, because the permissive branch is the one that keeps working.

A manifest that is absent is not a refusal. A board flashed from source has no
manifest, the boot page says exactly that, and the gate passes the image test for
it. A manifest that is present and disowns the running image refuses everything:
that device is running something its own record contradicts. Unchecked is
treated as absent, because the check has not answered yet and the boot page
carries the state.

The evaluation is a pure function over those four facts so the ordering can be
tested on the host against fixed vectors; the device half only fills the inputs
and logs the reason for a refusal.

## D82. STUB is a decision, not a state

The decision axis gains a fourth value between built and gated: STUB, meaning the
code exists and does nothing behind the claim. C12 SUB-GHZ RX is a status string
and C15 IR TRANSMIT is a stub that says "driver pending"; both said BUILT, which
is true of the file and false of the capability, and a reader takes BUILT for
implemented.

The alternative was to lower those two rows a level, and there is no level to
lower them to. The next value down the decision axis is REFUSED, which would be a
lie about two features we intend to build, and the state axis cannot carry it
either: UNPROVEN is a statement about observation, and these two are unobserved
for a different reason than C10, which has a driver and an app. Merging them
would let "the driver exists and cannot do what the claim says" hide behind
"nothing has run yet", which is the distinction the register exists to make.

A STUB cannot carry evidence, enforced at compile time like the refused rows: if
something behind a claim starts observing, the claim stops being a stub in the
same commit. The evidence axis is untouched. SIMULATED stays an evidence value
and remains a derivation and display question rather than a new word, so the
register gains one value on one axis and not two on two.

## D83. Generated pages come before translation, and drift is a build failure

The multi-language string table is scheduled after the pages it would translate,
because a page generated from the register and then translated is one pass, and a
page written by hand and then translated is two. Where a string can be produced
from the register it is produced from the register, never typed twice: the claim
page, the refusal list and the counts all come from the one list.

That rule only holds if drift is caught mechanically, so `make docs-check` in
`host/render` regenerates the claim page and fails when the committed copy
differs. A generated file that nobody checks is a hand-written file with a
comment claiming otherwise, and the C13 episode was exactly that: the refusal
page cited a row the register no longer carried, and nothing failed.

## D84. The scope is a signed token the device verifies, not a button

`hb_scope_confirm()` turned a boolean on because a screen asked it to. That made
the gate a restriction with a UI bypass: anyone holding the device could authorise
anything, and the evidence chain would faithfully record that an authorisation
existed without recording who gave it or what it was for.

The scope is now the content of a token signed off the device, naming the
operator, the target, the effects it covers, a case, and a window. The device
verifies the signature with the same ECDSA P-256 path the manifest uses, and
`hb_scope_confirm()` is deleted rather than deprecated: a function that still
exists is a function something will call.

Three consequences are accepted deliberately. A token with no trusted clock is
refused, so an air-gapped device that has never seen the network can install
nothing; the alternative is trusting an expiry nobody can evaluate. A valid token
is not a blanket yes: every effect and every named target is checked against it.
And every decision, allowed or refused, is an evidence record, because the audit
trail a client pays for is the one that says who authorised what, not only who
was turned away.

What this does not do: it does not sign anything (the station does, and its
tooling is not in this tree yet), and it does not revoke. Both are named in
`docs/AUTH/scope-token.md` so that "the token exists" is not read as "the token
lifecycle exists".

## D85. Two expiry modes, named differently wherever they appear

A token's bound is either a wall window or a session cap, never both and never a
fallback between them. The flags byte says which at issue time, and the device
answers each mode on its own terms: a wall token on a device with no disciplined
clock is refused, a session-cap token must carry a cap and no window, and a device
that loses its clock after install stops honouring a wall token instead of
continuing on the cap.

The reason is that the two are different promises. "This is authorised until
14:00 on Tuesday" and "this is authorised for the next thirty minutes of this
session" are both reasonable, and an operator signing one must not receive the
other. So the mode is a field on the token, a word on the screen (Mission Center's
Expiry row, the terminal's expiry line) and a field in every authz and effect
record, and the words are different: `wall window` and `session cap`.

The monotonic mode exists because the product has to be usable in the field
without a network. It is a labelled relaxation, not a silent one. A hardware RTC
remains the answer for a real window on an air-gapped device, and that is a board
decision, not this one.

## D86. An effect carries a proof, not a return code

HB_OK from a driver means the call was accepted, not that anything reached the
world. A keystroke that was typed and a keystroke the host executed look identical
to the caller, which is the H12 defect class on the keyboard path and the reason
B9 has a fifth piece.

So `hb_effect_run()` takes a body that fills in a proof: an observation the effect
itself produced and read back, in the effect's own terms. The GPIO app reads the
pin it just drove and records what the pin said. BadUSB will write a nonce into a
file on its own volume and read it out again. An effect that cannot observe itself
records `proved=false` rather than presenting its return code as evidence, which
is what the IR front end does today because no receiver is in the loop.

The seam exists before the features that need it on purpose: the alternative is
retrofitting a proof field into every effect call site after they are written, and
the call site that gets missed is the one nobody looks at.

## D87. Every band on the app page is derived, and the give-up order is written down

The chrome heights were six constants measured once on one board and then spent on
all of them. On a 240x240 panel they summed to more than the panel, and the content
region was given the remainder, which was one pixel. A page with one pixel to
explain itself in still rendered as if it had explained itself.

So the bands are functions of the line boxes of the faces they hold: the status
band is one small-face line plus its air, the header is its own rows, the action
bar is a button label plus padding, the activity strip is its label plus two lines.
The content region is what is left. Nothing on the page is a number that happened
to fit.

When the derived bands do not fit, a band gives something up, by decision and in
this order: the activity strip, because it repeats what the evidence case already
holds; then the header's axes line, folded from two rows to one of abbreviations;
then the action bar's padding, never its buttons. The content region never gives,
and it is held to a floor of four small-face lines, below which the budget is
wrong rather than the page.

The budget is printed into the harness layout report, so a frame's numbers are
read rather than guessed. A band that cannot fit is absent from the page; it is
never shrunk to a pixel and drawn as though it were there.

Amended the same day, after the first version was measured rather than trusted:

- The activity strip gives up a line at a time before it goes. Its height is its
  top rule, its padding, its label and its lines, including the gaps between those
  rows. Leaving the gaps out of the sum is how the box came to be 58 px while its
  own children needed 66, and the last line ended on the frame's last row.
- A band and the rows inside it are sized from one description, not two. The
  header was 88 px while its children needed 90, and the axes line was clipped by
  its own parent and dropped from the report entirely.
- The axes line takes the number of rows its words need at the width the panel
  gives it: one row at 320 px, two at 240 px, three at 170 px. The abbreviations
  are a give-up that fires only when the height is short, not a style chosen per
  board, and no board in the tree reaches it.
- The visible content region ends on a row edge. The region is measured, the last
  descendant edge that fits is found, and the region stops there; the pixels left
  over go to the band below, so the page is still full and a row is never drawn
  half-way. The scroll bar says more follows.
- The mark on a shortened line is chosen per face. The faces are subsets and do not
  all carry U+2026, and a face that lacks it draws a hollow box, which reads as a
  broken character rather than as a boundary in the text. Where the face has the
  ellipsis it is used; where it does not, three periods are, and no label may draw a
  codepoint its face has no glyph for at all.

## D88. No scan transmits: the two scans that did are passive now

D54 records that the Wi-Fi HAL is receive-only, and the README and the feature
matrix say the same in the operator's words. It was not true as built: the Wi-Fi
scan asked for `WIFI_SCAN_TYPE_ACTIVE`, and the BLE scan asked for `passive = 0`.
Both send frames - a probe request on every channel, a SCAN_REQ to every advertiser
that allows one - so the device was transmitting on two radios while the document
that lists what it will not do said it does not.

Both scans are passive now. The cost is stated rather than hidden: a passive Wi-Fi
scan takes longer, a hidden network shows as an empty SSID instead of a name, and a
BLE device that only ever answers a scan request is not discovered.

An active scan is a radio transmission and is the class D54 already names as
`HB_EFFECT_RADIO_TX`. If one is ever wanted it goes behind a signed token like any
other transmission, with the effect recorded and a proof of what was heard; it is
not a default and it is not a setting.

## D89. The dock is deleted, not shown conditionally

The bottom dock held five items at 96 px each: 480 px of content in a 320 px
panel, and 240, 170 on the smaller ones. It was hidden on every page it was
attached to, and none of its items had a click handler, so it could not be
reached or used even on the widest board.

The option kept open was to build it only where five items fit at their measured
width. Measured, they do not fit anywhere. The five labels at the small face are
34, 34, 53, 59 and 65 px (FILES, WI-FI, MISSION, SETTINGS, TERMINAL), 245 px of
text; an item adds a 16 px icon and padding, and the row adds a gap each, so the
five need about 390 px. The widest panel is 320 px before its own margins, and the
narrowest is 170. Fitting them would mean a label face smaller than the small one,
or dropping the words and leaving five icons - and an icon row with no words is
not navigation a first-time operator can read.

So the dock is gone: `hb_dock()`, `hb_dock_set_active()`, the item keys and the
`s_dock` member are removed rather than left hidden. The launcher's tiles are the
navigation, and a second navigation element that no board can carry is a surface
that looks finished and is not.

## D90. Every claim says what it needs, and the docs that repeated it are generated

A claim table with a state column tells a reader what the device can do and how
well that is known. It does not tell them what would make it true, or why a
refusal is a refusal rather than a gap. Two sentences per row do that: what has
to be true before the claim can be made, and why the decision is what it is.

Both sentences are held to the code behind the row. The needs sentence may only
name an input that path actually reads - a permission bit the launch path checks,
a scope the gate asks for, a module the HAL looks for. It may not name a test id
that does not exist, a board no test names, or a gate input the gate does not
read on that row. Writing it that way found three things: C34's console starts at
boot over UART0 with no grant in front of it, C30's planner carries no scope
requirement on purpose because it is the app that creates scopes, and C15's
transmitter does not exist on any board profile.

The second finding of the same pass is that the register was not the only copy.
`docs/FEATURE-INVENTORY.md` carried its own claim table and its own state column,
and both had drifted: it said "29 entries" for a 30-row register, and it listed
C10 WI-FI SCAN as PROVEN on a firmware no board has run. So the counts line in
that document is now generated from the register between markers, its duplicate
claim table is gone in favour of a pointer to `docs/CLAIMS.md`, and its app table
no longer repeats a state. `make docs-check` diffs both generated files, so the
next drift fails the build instead of shipping.

## D91. The register has a screen, and two ways in

The claim table had no screen of its own. Its facts were in a header, a generated
document and an app-page chip, and a buyer reading "REFUSED" on a tile could not
find out what was refused or why. A2 is that screen: a list of every row, refused
first, and a detail page per row showing the axes, the decision, what the row needs
and why it is what it is. Both are built from `hb_claims.h` on every visit rather
than cached, because a claim's state is derived and a cached page would be a second
place it could be wrong.

Two ways in, and one surface that is deliberately not one of them:

- The verdict chip on an app page opens that app's claim. The chip is already the
  register's one word for the app, so it was the natural door; it is now clickable.
- A `CAPABILITIES` row at the top of Settings opens the list. That row is a row,
  not a row with a button in it: as a label plus a button the two strings were
  content-sized inside a 240 px row and were drawn into the same box, which is the
  same defect the app rows had already solved.
- The launcher's register summary panel is not an entry point. It draws only when
  the board profile declares a side panel and there is room for three columns
  beside it (`hb_geo()`), and no profile in this tree sets `detail`. Hanging an
  entry on it would have been the dock again: a control on a surface no board
  draws. It is left alone, and the panel itself is now a known dead surface.

One rule changed with the screen. E1 required a declared band to be inside the
panel, which is right on a page that does not scroll and wrong on one that does: a
row below the fold of a scrolling page has coordinates outside the panel by
definition. E1 now skips the bounds check when the band has a scrolling ancestor
and leaves the clipping question to T2, which asks whether a non-scrolling ancestor
cuts it. The 30-row list is what made the distinction visible.

## D93 - Snapping ends on a whole row or a whole line, and the app views are the open number

Rule (from the review of the 240 frames): a multi-line row is one thing and moves
whole rather than being halved, and no line is ever drawn at partial height at a
boundary. Rule T6 in `check_layout.py` checks it on every frame: a cut label's
visible height must be a whole multiple of its line height.

The first mechanism, found after 21 frames failed: the content box took its height
from the layout engine rather than from `page_budget()`, so budget and box were two
sources of truth for one number and agreed only until the activity strip took its
share back. Setting the height after the fact did not take effect in the same frame,
which made it look like a layout quirk. The fix is where the height comes from:
`fit_workspace()` gives the box `b->content` before anything measures it, and the
strip gets `b->activity`.

The second: padding is part of the box but not of the content, so a page whose text
overflows the content area was still drawn into its bottom padding and clipped by
the box edge. A box that overflows now ends at the content boundary itself
(`edge + pad_t`, no bottom padding), and the same walk runs on boxes inside the page
that clip their own content.

Where it holds: the Capabilities list and detail, the claim page, settings, and the
app workspace, on all four boards. The 240 Capabilities list ends on whole rows.

What was open and is now closed: the 47 app-page frames. They were a stale count.
The change that closed them was not the one aimed at them: be0f040 made a page end
at its box edge rather than at its content box, and the app page's own snap was the
thing cutting those rows, so the frames were clean from then on while the list of
excepted frames still excused them. Checked rather than assumed: with the app_ble
rewrite stashed, the sweep is still 0 failed, so the rule was passing and the
exclusion list was hiding it. The list is deleted and T6 now applies to every frame
with nothing excused.

The pattern for an app view, proven on app_ble: it asks `hb_ui_app_region()` for the
content region the page will get, subtracts the parts it knows (the panel title's
line box, its note, its button bar), and hands the remainder to `hb_app_body_h()`,
which starts the body below the title and lets it scroll. No view names a height in
pixels, and the numbers it needs come from the one place that decides the region.

One thing the pattern needed that the first version missed: the panel is
content-sized and an aligned child does not contribute to a parent's content size,
so the panel collapsed to its title and clipped the body away. hb_app_body_h() now
states the panel's height - the title's line box plus the body, with the panel's own
padding counted in - rather than hoping the layout would find it.

The Terminal, answered at the page level rather than in the view. Two view-level
attempts failed first and are recorded because they failed for the same reason both
times: on a 240x240 board the app page spends 66 px on the activity strip and 89 on
the app, and no arrangement inside 89 px holds an output panel and a command bar. So
the strip yields: before the page gives the app its region, it measures whether the
app's column fits and drops activity lines one at a time until it does, which is
D87's give-up order applied to the need the column actually has instead of to a
constant. The Terminal then gets 155 px on that board, keeps three rows of commands,
and the output is whole. On the 135 px board the strip goes entirely and the bar
drops to one row that scrolls sideways, which is the app's own written give-up.

Still open, and it is not what T6 measures: app views whose rows are laid out at
absolute offsets inside a fixed-height body draw over their own panel when the body
is shorter than those offsets. The Terminal on a 240 board is the worst of them -
"QAREEN shell" is drawn across the HB SHELL panel's edge - and the BLE note on a 320
board runs past the panel's right edge. Those are overlap and width defects, not
line slices, so the rule above does not see them and they need the same rewrite view
by view, starting with the Terminal.

## D94 - The console is two surfaces: reads stay open, writes go through the gate

C34 recorded that `hb_console_start()` ran at boot over UART0 with no grant in
front of it, carrying `reboot` and `join ap`. The decision: a serial console is
not one thing.

Reads stay open, because they only report: `help`, `info`, `claims`, `time`,
`case`, `verify`, `head`, `manifest`, and the lock query.

Writes go through the gate as their own effect class, `HB_EFFECT_CONSOLE_WRITE`
(name "console write", permission `HB_PERM_SYS_ADMIN`), recorded like any other
effect with one gate call and no duplicate authorisation record: `lock set`,
`lock clear`, `join`, `ap on`, `ap off`, `xfer on`, `xfer off`, `reboot`. A
command that changes the device and does not go through the gate is a defect in
the same table as the rest (docs/AUDIT/effects.md).

Recovery is separate and labelled. When `hb_boot_trust_state()` is
`HB_BOOT_REFUSED` the console offers only `help`, `info`, `verify`, `head` and
`reboot`, prints a RECOVERY banner, and records `recovery:reboot`. It does not
run the normal command set, it exists only to make a device bootable again, and
it says so on the console and in the record. A device that can reach its normal
console and be gated is not in recovery, so the gate never needs a working device
to unlock a device.

`hb_effect_run_gated()` was added to return the gate's decision; `hb_effect_run()`
now delegates to it, so there is one authorisation path rather than two.

## D92 - The launcher's side panel is deleted, with the width it would have needed

The panel drew the system figures with their provenance and the four claim counts
beside the launcher grid. No board profile in this tree declares it, so it drew on
no board we build for: the same class as the dock (D89) and for the same reason,
a surface that draws nowhere makes the tree look finished when it is not.

What it would have needed to be real, measured rather than guessed:

- Width. Its widest line is "REGISTER 30" at 79 px on the xs face, and its stat
  lines ("MEMORY  78%", "STORAGE  41%", "BATTERY  96%") run to about 90 px. With a
  2 px gap and no padding, the panel needs 100 px to draw its own text whole.
- Room beside it. It only appeared when the grid still had three columns of 72 px
  after it: `avail - detail - margin >= 3 * 72 + 2 * gap`, which is 232 px of grid.
- So `detail <= avail - 240`. On t-deck (320 wide, 8 px margins) `avail` is 304 and
  the panel could have been 64 px: 36 px short of the 100 it needed. On t-watch-s3
  and cardputer (240 wide, `avail` 224) and on t-embed (170 wide, `avail` 154) three
  columns alone already exceed `avail`, so the panel could never have appeared at
  any width those boards have.

Deleted: the block that built it in `screen_home.c`, the `detail` field on
`hb_geo_out_t`, the computation in `hb_toolkit.c` that decided whether it fitted,
and the `detail=` column in the harness's geo table. If it comes back it comes back
as a decision with a board that has the 100 px, not as a field nobody sets.

## D95 - The provisioning boundary is one-way, and the boot screen says which side of it a unit is on

Decided by the person this firmware is for, on the research agent's evidence, and
recorded here because the card work depends on it.

Release-mode flash encryption write-protects `SPI_BOOT_CRYPT_CNT` and sets
`DIS_DOWNLOAD_MANUAL_ENCRYPT` (ESP-IDF v5.5, flash encryption), and eFuse bits
cannot be cleared. A device that has been through the provisioning ceremony can
therefore never take a plaintext UART flash again. What follows:

- Development units stay unencrypted with no secure-boot digest. The ceremony is a
  production build step with tests, not a menu item and not something done by hand.
- The boot screen states the board id, the firmware version, the build hash and the
  secure-boot state, so an unprovisioned unit cannot be mistaken for a provisioned
  one before anything is flashed.
- The card encryption root is an eFuse HMAC key (purpose 8) burned at provisioning.
  Card initialisation is refused by name on an unprovisioned device.
- Metadata and the evidence chain stay plaintext while artefacts are sealed. That is
  deliberate: a client's ability to verify the record outranks secrecy about what
  was done.

Two facts from the same study that constrain the design and are easy to get wrong:

- The DS peripheral on this part is RSA-only (TRM v1.8 chapter 22; no ECDSA
  anywhere). Nothing may assume DS signs ECDSA.
- While DS is signing it occupies the RSA accelerator and calls the AES
  accelerator, which cannot be accessed while DS works. A boot-chain signature and
  a card file write cannot overlap. That is a scheduling constraint to design
  around, not a defect to find later.
- GCM is available (`CONFIG_MBEDTLS_GCM_C` is default y and `sdkconfig.defaults`
  sets no mbedTLS options). XChaCha does not exist in this IDF fork.

## D96 - The infrared page on t-watch-s3: three shapes compared, one chosen, two kept with their numbers

The defect: on a 240x240 board the infrared page cut its first row. Measured, from
the frame's layout dump: content region 57 px, panel chrome 30 px (6 px padding top
and bottom plus a 16 px title line and 2 px), one row 24 px. Chrome and a row are
54, which leaves 3 px of slack, and the body was rounded up to a whole line (32),
so the panel asked for 62 px in a 57 px region and the cap on the panel cut the row.

The candidates, against the same four criteria.

| Shape | Correct on all four boards | Maintenance | Next defect | Undoable |
| --- | --- | --- | --- | --- |
| A. Shave the panel chrome on short boards (padding 6 to 2, title smaller) | yes, and it would change every page on that board to fit one | low today, high later: one more number per board to keep in step | makes the next defect harder, because it teaches pages to shrink their frame instead of their content | yes, but it edits every page |
| B. The body takes one row when a whole line does not fit | yes: the rule lives in one function, and a body is never taller than the region it computed from | low: no per-board numbers | makes the next defect easier: every page inherits a body that cannot overflow its region | yes, one function |
| C. The page gets a different shape on that board (title dropped, state moved to the header, or the page refused) | yes | medium: a second layout to design, draw and check per page | makes the next defect easier only for that page | yes, but it is a redesign |
| D. Let the panel exceed the workspace and scroll the page | no: the panel cap is what stops a button bar being pushed off the screen, and removing it moves the cut to the bar | high | makes the next defect worse, since every page then needs its own overflow check | no, it changes the page model |

Chosen: B. It is the only candidate that is correct on all four boards with no
per-board number, it leaves the page's cap doing its job, and it is one function to
undo. C stays open as the page-shape question, not as a fix for this row: if a page
ever cannot show its own title and one row, the answer is that the page has a
different shape there, and that is a design decision with its own comparison.

Recorded after the commit that carries it (a2b9f0d), not before, and said so here
rather than pretending the order was right.

## D97 - t-watch-s3 comes off the supported set, and the register says so

The board has no manifest. It exists as one capability row in `hb_caps.c` (240x240,
battery) and `manifests/README.md` already says there is no pin map for it anywhere
in the tree. The harness renders it, so its frames are layout evidence for a 240x240
panel, not evidence that the board works.

| Candidate | Correct | Maintenance | Next defect | Undoable |
| --- | --- | --- | --- | --- |
| A. Write a manifest with its real pins and input | no: no pin map exists in the tree or in any source we have read. A guessed pin map is a fabricated profile that would drive pins that may be wrong | high | makes every later defect worse, because the profile would be believed | no: once flashed it is a wrong board |
| B. Off the supported set; keep it as a render size; the register says it is not a supported target | yes: it states exactly what is known | low | makes the next defect easier, because "supported" now means something a check can test | yes |
| C. Delete the capability row and the harness board | yes, but it throws away the only 240x240 layout evidence we have | low | neutral | no |

Chosen: B. The supported set becomes the boards that have a manifest and an input
the firmware actually drives: t-deck, cardputer, t-embed, t-embed-cc1101. t-display-s3
and safe-s3 have manifests but declare `HB_INPUT_NONE`, so they are fallback profiles
for a panel and a serial log, not user-facing targets, and the register says that too.
t-watch-s3 keeps its frames and gains a state that says it is a size, not a product.

## D98 - The input map: which control is Back, which is Select

The firmware reads no keyboard today (`docs/PHASES.md` lists all four input drivers
as unwritten, and the UI's only input kinds are ENCODER and TRACKBALL in
`screen_home.c`), so every board with a keyboard is a screen nobody can drive. The
map below is the decision the driver is written against.

| Board | Move | Select | Back |
| --- | --- | --- | --- |
| t-embed, t-embed-cc1101 (encoder) | rotate | press | long press (600 ms) |
| t-deck (trackball + keyboard) | trackball, or the arrow keys | trackball click, or Enter | Esc, or Backspace |
| cardputer (keyboard matrix) | arrow keys | Enter | Esc, or Backspace |
| t-display-s3, safe-s3 | none declared | none | none: not user-facing targets (D97) |

Why this shape, against the same criteria: one control per action means a person
never has to learn two; long press for Back is the convention on single-knob devices
and it cannot be triggered by a rotation; Enter as a second Select on the keyboard
boards costs nothing because the key is already there. Back is never destructive:
it leaves a screen, it never confirms a format, a flash or a scope, and those keep
their own confirmation step. Select never spends money or starts a radio without the
screen's own gate.

Alternatives considered and kept: a two-button map (press for Select, double-press
for Back) was rejected because a double press is also how a person retries a press
that did not register, so the same gesture would both retry and leave the screen.
A dedicated Back button was rejected because the encoder boards have one control and
the keyboard boards have no spare key that a person would look for.

## D99 - the Cardputer keyboard: mask scan, and which GPIO is A0

The Cardputer keyboard is 56 keys behind a 74HC138 decoder: three select lines pick one
of eight rows, seven lines are read back, and a pressed key shorts the selected row to
its column line. Two things had to be decided before the driver could be written.

**One cell or the whole matrix.** The scan returns a bit per key, not the first key it
finds. Taking the first key down in scan order means that holding shift and then typing
a letter reports shift and swallows the letter until shift comes back up, because the
shift cell is scanned first: the classic "keyboard is one key behind" defect. The mask
costs one pass over 56 cells (already the pass we make) and a pick step that skips
modifiers. Chosen: mask. The single-cell scan lost because it is only correct when one
key is held at a time, which is not how people type.

**Which select line is A0.** The M5 documentation lists the decoder pins as A2/A1/A0
against G11/G9/G8, so the pin order in the docs is not the bit order. The driver writes
bit 0 of the row index to `kb_sel[0]`, so the manifest now lists the select lines in
decoder bit order: A0=8, A1=9, A2=11. The alternative, keeping the docs' order and
reversing the bits in the driver, lost because a manifest that is not in bit order is a
trap for the next board with a decoder, and because the reversal is invisible at the
call site. A reversed select order does not fail loudly: it types the wrong row, which
is worse than typing nothing.

The read lines keep the documentation's order (G7 first, down to G13) because that is
the order the reference implementation pairs with its column chart, and the column pairs
(0,1)(2,3)(4,5)(6,7)(8,9)(10,11)(12,13) only line up with that pairing. Neither the
select order nor the read order can be checked without the board: both are listed as
hardware-unverified in `docs/AUDIT/handover.md`, and the first thing to test on a real
Cardputer is that the top-left key is the backtick.

The T-Deck's keyboard is a different animal: an MCU at I2C 0x55 with an interrupt line.
**Corrected:** this entry first said that MCU sits on a bus the PN532 driver owns. It does
not. `hb_hal_board.c` installs the bus on `HB_I2C_PORT` and the sensor and probe code are
already clients of it; `hb_hal_nfc.c` contains no I2C access at all. So there is no bus
handle to factor out, and no second driver to race: the keyboard is another client of a
bus that is already shared. D100 records what that leaves to decide.

## D100 - the T-Deck keyboard: a client of the shared bus, polled, with the interrupt as a flag

The T-Deck declares a keyboard in its manifest (I2C address 0x55, interrupt line on 46)
and the firmware reports it as undriven. Before writing it, the question that mattered was
where the bus lives, and the answer was already in the tree: `hb_hal_board.c` installs the
bus on `HB_I2C_PORT` from the active profile, and `hb_hal_sensor.c` and the probe code are
clients of it. Nothing needs to be refactored out of the NFC path, because that path has
no I2C in it.

**Candidates for getting a key from that module.**

*A, polled client with the interrupt as a flag.* The input poll reads the interrupt line
as a plain GPIO input; when it is asserted, one short I2C read fetches the key. No GPIO
interrupt handler, no queue, no task.

*B, interrupt handler posting to a queue.* The interrupt line gets a real ISR that posts
to a queue the input poll drains.

*C, a separate driver file with its own task that owns the module.* The keyboard gets a
task, a queue and a file of its own, and the input layer asks it for events.

A wins on all four tests. Correct on all four boards: only the T-Deck declares this
module, and A keeps the whole decision inside one function that no other board reaches.
Maintenance: one read call and one edge detect, in the file that already turns hardware
into the UI's vocabulary; B adds an ISR that must not touch I2C (the driver is not
interrupt safe) so it needs a queue anyway; C adds a task and a second lifetime to reason
about for a device that produces a keystroke when a human presses a key. Next defect: A
leaves the keyboard next to the encoder and the matrix, so a new board's input lands in
the same place and the UI keeps one vocabulary; C splits it, and the next person has two
places to look. Undo: A is a branch in `hb_hal_input_poll()` and one init block; B needs
its handler removed from the interrupt table; C needs a task deleted.

B lost because the ISR cannot do the read itself, so it is A plus a queue for no gain at
this rate. C lost because it buys concurrency this device does not need and costs a task,
a queue and a second file.

**Not decided here, because it needs a source first:** the module's wire protocol. What
the read returns (a character, a scancode, a byte with modifier bits) and what has to be
written before the read is not in the tree, and inventing it is exactly what D97 refuses.
The next step is to read LilyGo's keyboard firmware for the T-Deck and record the protocol
with its source, the way the Cardputer's pins were recorded, before any driver code is
written.

**Amended once the protocol was read.** LilyGo's master example reads a byte
unconditionally in its loop and never consults the interrupt line, and no source we can
cite states that line's polarity. So the interrupt-as-a-flag part of A is dropped: the
driver reads one byte per poll. The reason is the same one that made A win in the first
place - a wrong guess about a line's polarity is a keyboard that never types, while an
extra byte read at 50 Hz is a fraction of a 100 kHz bus. The protocol itself is recorded
in `docs/BOARD-PROFILES.md` with its source.


## D101 - The app page was given a region smaller than its own panel

Found by the rewritten sweep, not by eye: `app-subghz` on t-deck drew one row and
cut the rest, and on t-embed-cc1101 it cut the second row by 2 px. The checker
measured 14 px of a 16 px line, which is the signature.

The cause was three numbers disagreeing. `hb_app_body_for()` measured the body
against the workspace box, but the panel is drawn inside the workspace's own
padding (12 px on a 240 px board), so the body was that much taller than its room.
And it asked for the region as it stood, while the activity strip still held six
lines, so the panel was built small; only afterwards did the give-back loop free
the strip, and the freed pixels went back to the strip rather than to the page.

Candidates, compared on correct-on-all-four-boards / maintenance / next defect /
undoable:

1. Subtract the workspace padding and keep the standing region. Two rows visible,
   the page's own note hidden below the fold. Cheap, but it buys a green frame by
   dropping a fact the page exists to state. Rejected.
2. Ask for the largest region, keep the panel capped at the workspace. The panel
   still cannot grow, so the body stays clipped. Measured: 20 failures, worse than
   the 14 it started from. Rejected.
3. Ask for the largest region, subtract the padding, and cap the panel at the page
   rather than the workspace. The strip yields its lines (D87), the workspace grows
   to hold the panel, and a panel taller than the page is reported by the sweep as
   a clip instead of being cropped in silence. Chosen.
4. Rebuild the view after the give-back loop. Correct in principle, but it builds
   every page twice and doubles whatever side effects a view has. Kept as the
   fallback if 3 proves insufficient.

Chosen: 3. `hb_ui_app_region()` and `hb_ui_app_region_max()` now subtract the
workspace padding, `hb_app_body_for()` asks for the maximum, and the panel's
`max_height` is the page. Sweep: 14 failures before, 12 after (the two it exposed
were the settings frames, fixed in D102 and D103).

## D102 - `hb_app_body_fit`: a paragraph is a label, a row is a box

The fit function had one branch for "the first child is taller than the body":
cut the body to whole line boxes. That is right for a note, whose rows are its
line boxes. It is wrong for a row, which is a box of two labels: a stacked row is
36 px, and the line arithmetic gave the body 15 px, slicing 'Granted mask' through
its first line on both 170x320 boards.

Candidates:

1. Apply the line cut only when the first child is a label, and make the floor the
   first row's own measured height. Chosen.
2. Force the body to one `hb_app_row_h()` (22 px). The stacked row's second line is
   still cut - measured, the violation just moved from 'Granted mask' to
   '0x00000107'. Rejected.
3. Stop stacking rows and ellipsize the name instead. That trades a sliced row for
   a lost value. Rejected.

Chosen: 1. A page with less room than one whole row is over-full, and the sweep
says so; this function no longer hides it.

## D103 - The settings bar: two buttons have to stay on one row

`app-settings` failed on t-embed and t-display-s3 once D101 gave the page the room
it actually had. The bar wrapped to 97 px on a 170 px board, and 53 px of the
region is the difference between three rows of preferences and one.

Candidates:

1. Short label on a narrow board: 'OPEN' instead of 'ALL SETTINGS'. Fits beside
   MOTION in one row (measured 134 px of 154). Chosen.
2. Move the second action into the panel as a row. The right shape long term, but
   `hb_app_row()` has no click handler yet; that is a new API, not a fix.
3. A smaller button face. The design system has four sizes and the bar is already
   at the smallest that holds a label. Not available.

Chosen: 1, on the width test `dw < 220`. Wide boards keep 'ALL SETTINGS'. The word
matches the 'OPEN >' affordance the settings screen already uses for the same move.

## D104 - The Wi-Fi page's option rows: six explanations, five eliminated by experiment

The sweep said the Wi-Fi page had no `Scan` on it, on every board. Instrumented,
the page showed all eleven rows created in order (Scan first), the options
container 300 px wide and 74 px tall between the counter and the footer, and the
frame dump listing no option text at all. "Rows exist, container has a size,
nothing paints" has six plausible explanations. Each was tested on its own so a
result ruled one out instead of confirming one.

1. No layout on the container, so its children stay 0x0. Eliminated: the
   container is a flex column (`hb_appbox.c`, `LV_FLEX_FLOW_COLUMN`), the rows are
   given an explicit size by `hb_row()` (`hb_toolkit.c:316-321`,
   `lv_obj_set_size(o, w, rh)`), and the registry beside the frame carries the
   four visible rows at 14..305 by 138..205 - real boxes, laid out.
2. The container clips them to nothing. Eliminated: `opts_h` is 68 px, four rows
   of 17, and the frame image shows four rows.
3. Created before the container is sized and never re-measured. Eliminated: one
   layout pass gives them their final boxes; the image is drawn from those boxes.
4. The draw callback bails on a zero-height area. Eliminated: the callback runs
   and paints (the frame image shows `Scan run`, `Results 0 found`, `Join
   selected`, `Stop cancel`).
5. Hidden or transparent layer. Eliminated: the box is on the active screen with
   a covering background, and its pixels are in the frame.
6. The dump only records what it can enumerate, so absence there is not absence on
   screen. **Confirmed.** `hb_row()` is not made of `lv_label` objects: it paints
   its own two strings in a `DRAW_MAIN` callback (`row_draw_cb`). The frame dump's
   text list is built by walking `lv_label` objects, so a page whose whole option
   surface is drawn that way reads as empty to the checker while being fully
   visible on screen.

That left two separate defects, and both were real:

- The page: `hb_appbox_begin()` asked `hb_ui_workspace_height()`, which is the
  region as it stands, so with the activity strip holding its lines the box got
  89 px, spent 12 on padding, 18 on the strip, 15 on the counter and 15 on the
  footer, and gave the options 0 px. It asks `hb_ui_app_region_max()` now, the
  strip yields its lines (D87), and the box gets 143 px and four rows.
- The checker: E1 looked only at the label list. It now also accepts a string from
  the box registry when that box lies inside the page's content region, which is
  where a custom-drawn row records itself.

Proved rather than assumed: with the product fix reverted, the sweep goes to 222
frames, 2 failed, both `E1: expected 'Scan' is not on the page`; with it restored,
222 frames, 0 failed.

One trap to carry forward, from the parallel LVGL research and not yet hit:
`lv_obj_pos.c:92-93` returns early when a width or height was written by a layout
("If the width or height is set by a layout do not modify them"), so once a layout
writes `w_layout`/`h_layout` a wrong value is never recomputed; upstream issue
lvgl/lvgl#8051 is that class, closed on master in 2025. We switch layouts in more
than one place (the stacked row, the wrapping bar). A rule that compares a child's
size before and after a forced `lv_obj_update_layout` is the cheap harness check
for it, and it belongs in the same pass that next touches the layout code. A checker that passes both ways would have proved nothing.

## D105 - Four high findings from the audit: what each fix does and what it costs

Q06, the session-cap token that authorised nothing. Two faults, one cause: the
clock rule was written above the branch that decides which mode needs a clock, in
`hb_token_verify`, in `hb_token_covers` and in `hb_scope_token_valid`, so the mode
the header calls "runs without a clock" was refused for having no clock. And
`hb_gate`'s `token_covers()` rebuilt a partial token out of six scope fields and
judged that, so a token that did install was then seen as a wall-window token that
expired at the epoch. Chosen: the clock check moves inside the wall-window branch,
and the scope keeps the verified `hb_token_t` whole (`hb_scope_t.token`), which
the gate passes to `hb_token_covers`. The rebuild was the defect: every field not
copied was a silent policy change, and three were missing. The host suite now
carries the case that would have caught it - a session-cap token with no clock at
all verifies, covers an effect it names, and still refuses a target outside its
scope: 32 checks, 0 failed, up from 30.

Q07, "in scope" refused for an in-scope target. The scope holds its CIDR in wire
order (`hb_token_parse_cidr` memcpy's the parsed bytes); `app_recon` passed
host-order literals, so `(0xC0A8010A & 0x00FFFFFF) != 0x0001A8C0` and every
candidate read "refused". Chosen: `hb_scope_allows(const uint8_t ip[4])` converts
once inside, and the app passes `{192,168,1,10}`. A byte literal cannot be
mis-ordered, which a comment cannot promise. The alternative - a `hb_ip4_be()`
helper callers must remember - fixes only callers who remember. The claim that
recorded this as a known gap in `hb_claims.h` (C31) now states the fixed
behaviour, and `docs/CLAIMS.md` is regenerated.

Q08, the BLE advertisement walk. `flen` is written by any device in radio range;
the loop bounded `i` and `i+1` but not the element body, so an element declaring
200 bytes inside a 31-byte advertisement copied 175 bytes of the NimBLE buffer
after it into the name on screen. Chosen: bound the element (`i + flen + 1 > len`
ends the walk) and clamp the copy to what is left, which keeps a truncated name
from a well-formed sender whose last element is a byte short. The walk index
became a `size_t` as well: a `uint8_t` i wraps on a large `flen` and the loop
never ends. NimBLE's own parser is the better long-term answer and is recorded as
the direction for the next time the scanner is touched.

Q11, the evidence index that reported success without a line. `fopen`, the write
and the flush were all unchecked and the function returned HB_OK. Chosen: build
the line, write it, flush, fsync, close, and return HB_ERR if any of that failed,
leaving the artifact, its metadata and the chain record in place - they agree with
each other, and it is the index that is short. The verifier now says so: "the
index is short by N record(s)" rather than calling it a broken chain, which is the
difference between a card that lost a line and evidence that was tampered with.
Removing the artifact on an index failure, as one candidate suggested, would have
left the chain naming a file that is not there - a worse lie than a missing line.

## D106 - Q14: the rule engine becomes the shipped path, and the tests join the gate

The engine was written, tested and never called: `grep hb_detect_` outside its own
file returned nothing, and the Defense app counted deauths, beacons and twins with
a private copy of the same rules. Two implementations of one rule can disagree
about the same frame and nothing on screen says which one spoke.

Chosen: a raw entry point, `hb_detect_feed_raw()`, that parses one 802.11
management frame exactly as the radio hands it over and feeds the rules, and the
Defense app calls it from the promiscuous callback. The app keeps its frame
counters - counting frames is not a rule - and takes the twin verdict from the
engine's findings. The auditor's preferred shape was to feed the engine from
`hb_hal_wifi`'s callback; that puts policy in the HAL and makes the radio layer
depend on a rule engine, so the parser went into the engine and the app calls it.
Same single source of truth, one layer further up.

Why the alternatives lost: leaving both implementations is the defect; deleting
the engine keeps the untested copy; a library nobody calls is what the tree
already had.

The parser is bounds-checked the same way the BLE walk now is (Q08): an element
that overruns the frame ends the walk instead of being read. Four vectors cover
the shipped path - a beacon from a second BSSID firing R4a, one deauth being a
frame and not a finding, an element claiming 60 bytes of a 40-byte frame, and a
10-byte frame - so the code under test is the code that runs: detect 38 passed, 0
failed, up from 34.

Also fixed while here: `make tests` ran only the gate and token vectors. The
detect and RSN suites existed and passed when run by hand, which is how Q14's dead
engine stayed green. All four now run in the gate.

## D107 - Four more high findings, and one of them was a whole class

Q10, two apps indexing a three-entry table with a six-value enum. The terminal's
`mode` and the Monitor page's Radio row both did `M[hb_hal_radio_mode()]`, so
holding the NFC, sub-GHz or IR radio read past the end of the array and printed
whatever pointer followed it. Chosen: `hb_radio_mode_name()` as a static inline
switch in `hb_hal.h`. The array cannot fall out of step with the enum, because
adding a mode without naming it is a compiler warning at that switch. Extending
the two arrays would have been the same bug with three more chances; clamping the
index hides it.

Q12, a task that finishes before it starts is "running" forever. `xTaskCreate` can
run the new task on the other core before `hb_task_start` reaches its own
`t->running = true`, so a short job cleared the flag and the caller set it again:
the app showed SCANNING until reboot. The flag goes up before the create and comes
back down if the create fails; and the two callers that ignored the result
(`app_wifi`, `app_ble`) now read it, clear their own busy flag and, in the Wi-Fi
app, say why. The semaphore design is better and is recorded as the direction; it
is a framework change, not a defect fix.

Q15, the CSI timer outliving its labels. `lv_timer_create`'s handle was discarded
and nothing deleted it, so after leaving the app the timer wrote into labels the
framework had freed - a use-after-free every 500 ms. The handle is kept and
deleted in `stop()`, replaced rather than duplicated on a second `view()`, and
deleted by a `LV_EVENT_DELETE` callback on the page root so a path that never
reaches `stop()` still cleans up. The other three apps that create timers
(`app_ble`, `app_wifi`, `app_defense`) already delete theirs in `stop()`; CSI was
the only one that did not.

Q16, the management AP could not start before a scan. The only `esp_wifi_init` in
the tree was inside the Wi-Fi HAL's scan path, so the Settings AP toggle - which
can be the first Wi-Fi action after power-on - called `esp_wifi_set_mode` on an
uninitialised driver and failed silently, and `hb_netmgr_init`'s own
`esp_wifi_get_mac` failed the same way. The HAL exposes `hb_hal_wifi_ready()`,
`hb_netmgr_init()` calls it at boot, and `hb_netmgr_ap_start()` retries it and
logs a refusal instead of leaving the toggle to redraw as OFF with nothing said.
`esp_wifi_start()` returning `ESP_ERR_WIFI_STATE` is treated as already-started,
which it is once the HAL has brought the driver up.

## D108 - Q42: a page that only scrolls down cannot hold a row that is wider than it

The settings page put three cards of 245 px each in a `LV_FLEX_FLOW_ROW` inside a
page whose scroll direction is vertical only. 735 px of cards in a 320, 240 or
170 px page means the second and third columns sit off the panel with no gesture
that reaches them: the permissions, the management toggles and the about card
were invisible on every board we ship.

Candidates, compared on "correct on all four boards / upkeep / next defect /
undoable":

- **F1, stack the three cards in a column** (chosen). Each card takes the page
  width, the page grows downwards, the reader scrolls the way every other page
  scrolls, and one code path serves 170, 240 and 320 px. Costs: a taller page.
- F2, make the row scroll sideways. Rejected: it introduces the only
  horizontally scrolling surface in the product, so the reader has to discover a
  gesture nothing else uses, and the frame checker can no longer say that any
  label off the side is a defect.
- F3, shrink the cards to a third of the page. Rejected: 56 px of card at 170 px
  holds neither "PERMISSIONS" nor a permission name; it moves the defect from
  "off the panel" to "unreadable on the panel".
- F4, one card at a time behind a pager. Rejected: a new interaction to build,
  wire and verify on four boards, and it hides two of the three facts behind a
  control the operator has to find.

### The checker rule that was missing, and why it was missing

`check_layout.py` T2 said "a label clipped by an ancestor that does not scroll".
It was evaluated as `not v and not sc`, where `sc` is true if *any* ancestor can
scroll. Every page in this product has a vertically scrollable body, so `sc` was
true on every page and T2 could not fire anywhere. The question it should ask is
narrower and answerable from the report: is the label inside **its own parent's**
box, and can **that** parent scroll? The frame dump now carries the parent's box
(`px1..py2`) and the parent's scroll flag (`psc`) for every text, and T2 asks
exactly that. A separate rule covers the axis: a label crossing the panel's left
or right edge is a defect whatever its ancestors can scroll, because no page here
scrolls horizontally.

Numbers, in the order they happened: 222 frames / 0 failed under the old rule;
222 / 63 with the new rule and no fixes; 222 / 17 after the three fixes below.
The count moved only when a fix landed, which is the evidence the rule sees the
class rather than the page.

Two further defects the new rule found and this change fixes:

- **The status bar on a 170 px panel.** The bar sheds items until it fits, and
  measured the fit as `lv_obj_get_width(left) + lv_obj_get_width(right)`. A
  content-sized row that overflows its parent is handed a width of **zero**, so
  the test read 0 px for a right cluster holding a clock and five icons and
  declared every 170 px bar a fit; the clock was laid out at x=-23, off the panel,
  on all 26 narrow frames. It now sums what the clusters hold, and the clock is in
  the shed list last (time is a fact; the bar gives up its least useful fact
  first, but a clock outside the panel is not a fact).
- **The lock card.** `hb_card(parent, 400, 250)` centred on a 320 px panel hangs
  40 px off each side and every line inside goes with it. It takes the display
  width when the display is narrower than 400. `lv_obj_get_content_width(parent)`
  answers 0 at build time, before the parent is laid out, so the width comes from
  the display.
- The frame dump also skipped nothing for hidden objects: a shed status-bar item
  still reported the box the last layout gave it, so a hidden item kept failing
  the sweep from a position nobody could see. Hidden objects are skipped now.

Still open at the time of writing (15 frames), each named so the next pass does
not have to rediscover it:

- `hb_app_row` stacked rows whose key wraps to two lines inside a two-line row:
  "Out of scope blocked", "Artifacts this session", "Same SSID, 2nd BSSID" and
  their values on `03-defense-center`, `04-mission-center`, `app-mission` and
  `app-defense`. The key is set to `LV_LABEL_LONG_DOT` with `lv_pct(100)`, so
  either the percentage is resolving before the parent is laid out or the dot mode
  is being lost; the row's own measurement says two lines and the key draws two.
- `08-capabilities`: "C19  CREDENTIAL CAPTURE" is 169 px in a 153 px cell and
  runs off a 170 px panel.
- `10-csi-motion`: "no frames: nothing heard" (185 px on a 170 px panel), the
  readout "0 pkts   metric 0   base" (203 px in a 130 px row), and the vertical
  "Reading" label, which is 111 px tall inside a 21 px row.
- `lock` on 170 px: the two digit keys at the end of a pad row at x=-13 and
  x=167, one digit wider than the card.

## D109 - Q77 closed: the warn gate now derives its source set, and three buffers that could not hold their worst value

`make warn` compiled a hand-written list in `host/render/Makefile`. That list did
not contain `hb_sys.c`, so the one file Q77 closed pointed at was never compiled by the
gate that was supposed to catch it, and the gate passed for months while the
device build carried the risk.

Candidates:
1. Add `hb_sys.c` to the list. Closes this instance and nothing else; the next new
   core file repeats the defect silently.
2. Derive the compile set from `CMakeLists.txt`. Correct, but 33 of the 82 device
   sources need ESP-IDF headers the host does not have, so the host would either
   fail to build or need a per-file filter with no record of why.
3. Keep the list and add a gate that derives the device set from `CMakeLists.txt`
   and fails when a source is neither compiled nor excluded with a reason.
   Chosen: it makes the list self-auditing, keeps every exclusion a written
   decision (`host-excluded.txt`), and cannot silently pass.

`check_srcset.py` runs first in `make warn` and prints
`srclist: 48 sources compile on the host, 82 in the device build, 34 excluded with a reason`.
It failed on its first run (it caught `hb_log.c` and `hb_display.c` before they
were decided), which is the red run that makes its pass worth something.

Consequences of making the set honest: `hb_log.c` is now in `SRC_HB`, so the
harness runs the device's real log ring instead of the second implementation in
`stubs.c`, and the host needs a FreeRTOS mutex stub. Three buffers are sized for
the worst value they can print: `hb_sys.c` `buf[24]` (a failed `localtime_r` left
`tm` uninitialised, and `%02d` of a wild int is 11 digits, so 8 bytes could not
hold it), `hb_widgets.c` `raw[12]` (`%d` of a wild int is 10 digits plus `%`), and
`app_sensors.c` `why[40]` bounded with `%.24s` for the chip name.

## D110 - Q60-Q62 closed: a launch of a running app is not a launch, and Home stops it

Three defects with one shape: the launch path treated a second launch as a fresh
one. `hb_app_launch` returned `HB_OK` for an app already running, so the caller
rebuilt the page and created a second timer while the first kept writing into what
the rebuild had freed; Home changed the foreground without stopping the app, so the
timer and its radio stayed alive behind the launcher.

Candidates for the state question:
1. Make the second launch a no-op that still returns `HB_OK`. Callers cannot tell a
   launch from a refusal, which is what produced the duplicate page.
2. Return `HB_ERR_STATE` and have the two callers act on it. Chosen: `hb_ui_open_app`
   returns early, so there is no second view and no second timer, and the caller
   learns what happened.
3. Make launch idempotent by reusing the existing view. Correct in principle, but
   the view belongs to the app's own code and there is no handle to reuse.

Candidates for Home:
1. Set the foreground to NULL and leave the app running. What it did; the timer and
   the radio outlive the screen.
2. Stop the app in `hb_ui_show_home` before clearing the foreground. Chosen: one
   place owns "the app is no longer in front", and `hb_app_stop` runs the app's own
   cleanup, which is the only code that knows what to release.
3. Stop every running app on Home. Rejected: only one app can be in front, and
   stopping others would end work the operator did not end.

The check is a harness scene rather than a claim: `make lifecycle` launches, tries a
second launch, goes Home and launches again, and fails on a second timer, an app
left running, or a radio Home did not give back. Reverting the two fixes turns it
red (4, 4 and 3 failures on wifi, ble and csi); restoring them turns it green. One
honest limit: no shipped app holds the radio at launch (app_wifi takes it inside
its scan worker and releases it there), so the radio assertion is a guard on the
path, not a demonstration; the arbiter's own acquire/release is covered by
`test_radio.c`.

## D111 - Two gates that account for themselves, and a tool that turns "sometimes" into "every time"

**The test set.** `make tests` listed six suites by hand, and the directory held
eight: `test_crypto.c` (needs mbedtls) and `fuzz_rsn.c` (a fuzzer with a runtime
budget) never ran, and nothing said so. Candidates: (1) add the two missing lines,
same defect one level up; (2) run every `test_*.c` from a glob and let a suite
declare what it links in a `// deps:` line at the top of the file; (3) glob plus a
gate for everything else in the directory. Chosen: 2 and 3 together. The runner and
the gate share `runlist.py`, so they cannot disagree; `host/tests/excluded.txt`
records the two exceptions with their reasons; `check_tests.py` fails on any file
that is neither run nor excluded. Proved red by dropping `helper.c` into the
directory (`check_tests: these sources neither run ... nor are excluded`) and green
without it: 7 suites run, 2 excluded with a reason.

**The crash class.** gcc 11.4 has no `-ftrivial-auto-var-init`, which is why the
GPIO crash could not be reproduced on demand. `pip install ziglang` gives zig 0.17.1
with clang inside it, and clang has the flag. `make pattern` builds our sources with
`-ftrivial-auto-var-init=pattern` and runs eleven app scenes plus the lifecycle. The
unguarded GPIO page died at rc 139 under it every time; the committed page is clean
on every board. That is the measurement that was missing, and it costs 17 seconds.

flawfinder 2.0.20 is installed and runs, but it is advisory only: 3 hits at level 4
or above across `src/` and `interfaces/`, all of them `snprintf`-adjacent patterns
we already handle. It is not a gate.

## D112 - The sixth hand-written list, and the row-value guard

The sweep carried two written lists. Its board list held `t-watch-s3`, which has no
manifest (D97), and missed `safe-s3`, which has one and renders. Its app list held
sixteen ids by hand. Both are now derived: the boards from
`components/qareen/boards/manifests/*.json`, the apps from `./render apps`, which
walks the registry through `hb_app_count`/`hb_app_at`. The sweep fails when either
derivation comes back empty, so a broken derivation is a red gate rather than a
smaller number. That makes five hand-written lists found wrong in one night (sweep
glob, `make tests`, `SRC_HB`, the warn set, this pair), which is why the rule is now:
if a human wrote a list of things that should be discovered, derive it or gate it.

The row-value guard is a harness scene, `./render rowfmt`, and it exists because the
GPIO crash was a class, not an instance: every value a row can receive goes through
the same setters, including the two that are easiest to get wrong - a pointer into a
buffer the caller overwrites, and a value that is NULL, empty, or wider than any
cell. The rows are drawn by the toolkit's paint path rather than as labels, so the
scene asserts that the surface survives (height unchanged, identity strip intact, no
crash) and relies on `make pattern` to turn a kept dangling pointer into a fault.

**Superseded 19 Dec 2026 (audit item 22).** The scene died with the box, and its coverage
died with it rather than moving: every setter it drove was the box's own, so a row setter
that only the box used was coverage of the box. The page path is proved by the appcall
cases in `check_applayer` instead, which drive the sheet's rows through the same apps.

## D113 - Q82: the pin numbers have one owner, and the host claims the board's own pins

`boards/hb_board_pins.h` carried ten `HB_PIN_*` macros under the instruction
"Change here, not in drivers". Nothing read them. `hb_hal_host.c` claimed its own
ten numbers (37, 34, 33, 2, 1, 12, 10, 7, 6, 5), which matched neither the header
nor any profile, so on the host GPIO 5/6/7 were held and 8/9 free while the device
held 8/9 and left 5/6/7 free. Every GPIO frame rendered on the host was therefore
evidence about a board that does not exist.

Candidates:
1. Make the profiles derive their pins from the header. Rejected on evidence: the
   six profiles are generated from their own manifests (Cardputer, T-Deck,
   T-Display-S3, T-Embed, T-Embed CC1101, safe) and the header matches none of them,
   so this would replace five real vendor maps with one stale sketch.
2. Keep two lists and compare them in a test. Correct but leaves the drift possible
   between runs; the test would be the only thing holding the two together.
3. One claim function, `hb_board_claim_pins()`, called by both backends, with the
   profile as the only source of numbers, and the dead macros deleted. Chosen: the
   host and the device cannot disagree because they run the same code over the same
   generated table, and the header keeps only the two bus numbers the drivers use.

The check is `host/tests/test_board_pins.c`: for all six profiles it claims, then
asserts that every pin the profile names is held with a holder name and that nothing
else is held. Proved red by deleting the `batt adc` claim (every profile failed),
green with it: 522 checks, 0 failed. The frame for `app gpio` on the host now shows
"Pin none free / Held by the board" for the active profile, which is the board's own
answer rather than the harness's.

Side effect worth naming: `hb_board_profile.c` was excluded from the host build only
because of one `sdkconfig.h` include, so the host could not run the profile at all.
It compiles on the host now (the include is guarded), which is what lets the host
claim the same pins as the device.

## D114 - Q84: the exclusion list is checked, and the warn gate now grows by itself

`check_srcset.py` split each exclusion on two spaces and never checked that a reason
followed, so a line holding only a path was accepted and the closing line still said
"34 excluded with a reason" - it counted lines, not reasons. A source could be taken
out of the warn gate by typing its path alone. Fixed: an exclusion with no reason
fails the check by name, proved red with a path-only line.

The second half is the one that shrinks the hole instead of guarding it. A prose
reason cannot prove a file *cannot* compile, so the check now compiles every excluded
source with the same flags `make warn` uses and reports the ones that build. Ten of
the 33 did: hb_hal_ir.c, hb_hal_nfc.c, hb_hal_subghz.c, hb_boottrust.c,
hb_boottrust_card.c, hb_chain.c, hb_manifest.c, hb_perm.c, hb_proto.c, hb_store.c.
`make warn` compiles SRC_HB plus that derived list, so the gate went from 48 sources
to 60 without a single file being hand-added, and all 60 fit their buffers. The
remaining 23 genuinely need ESP-IDF and stay excluded, with the count printed every
run so the number is visible rather than asserted.

## D115 - Q85, Q86, Q87: capture has an owner, the enable comes last, and a release that fails says so

Q85. `hb_hal_wifi_csi(true, ...)` set `esp_wifi_set_promiscuous(true)` before three
calls that can fail, and returned without undoing anything. A failure there left
capture running, the driver calling the app's callback, no CSI configured, and the
app releasing the radio - so the arbiter said idle while every frame on the channel
was copied. Fixed by configuring first and enabling last, with a single unwind path
that clears the CSI flag, clears the promiscuous bit, drops the callback and releases
capture.

Q86. One promiscuous bit, two features, no owner. Candidates: (1) leave it to the
radio arbiter and document that callers must acquire first - that is what the tree
did, and nothing enforced it; (2) a second arbiter in the Wi-Fi driver; (3) a capture
arbiter in `hb_radio.c` next to the existing one, same rules, same lock, refusing a
second owner by name and counting refusals. Chosen: 3. It copies the mechanism that
already exists instead of inventing a second one, it lives in a file that now
compiles on the host, and `host/tests/test_radio.c` exercises it. CSI and the passive
monitor now pass their owner ("csi", "defense") through the HAL, so a second feature
asking for capture is refused with the holder's name instead of silently clearing the
bit under it.

Q87. `hb_hal_radio_release` returned void and gave up if its 50 ms mutex take failed,
leaving the radio held by a caller that had already gone: every later acquire refused
with the name of a feature that is not running, only a reboot clearing it. It returns
`hb_result_t` now, retries the take once, and logs the owner and the current holder on
failure. A release by someone who does not hold the radio is refused and counted
rather than treated as a no-op, so a stray release cannot hide a bookkeeping bug.

Proof: `host/tests/test_radio.c` (24 checks) covers acquire, refusal by name, refusal
counting, no theft by a stranger, nested acquire, mode mismatch, capture single-owner,
capture refusal and release by a non-holder. The "lock busy" path cannot be provoked on
the host - there is no way to make a host semaphore time out - and the suite says so.
The lifecycle scene now shows the radio genuinely held: `radio='csi'` after launch and
`radio=''` after Home, where before the host stub answered "always OK" and the
assertion was vacuous. Also: an earlier report of mine said the arbiter was covered by
`test_radio.c` when no such file existed; it exists now, and the claim was wrong when
it was made.

## D116 - Q89 closed, Q90: the shipped firmware carries no key, and the evidence key has its own id

Q89 closed. `hb_keys.h` defined two development PEMs with no guard and `hb_crypto.c`
compiled the manifest one into the key table unconditionally. The matching private
keys are in this repository (`host/tests/fixtures/`), and the audit compared the
base64 bodies rather than assuming: the PEM in the header is byte-identical to
`manifest-signing.pub.pem`. Anyone holding the tree could sign a manifest for a
modified image and the device would report it VERIFIED; the same material covers the
evidence head. The header's "must be replaced at provisioning" had no mechanism
behind it - the table is a static const in firmware and there is no NVS or DS path.

Fix, the narrow one: the ids and PEMs and both key tables are `#ifdef HB_HOST_BUILD`.
On a device `hb_crypto_keys()` and `hb_crypto_evidence_keys()` return nothing,
`find_manifest_key()` finds nothing, and `hb_crypto_verify_msg()` /
`hb_evidence_head_verify()` return `HB_ERR_MANIFEST_KEY`, which every caller already
treats as a refusal. The device fails closed, which is the honest state of a device
that has not been provisioned. A `#error` fires if a development PEM is ever visible
to the device build again, so the hole cannot reopen quietly. The provisioning
sentence is gone and replaced by the open question, written in the file: DS blob or
NVS key with a first-boot ceremony, researched and compared before either ships.
Provisioning is explicitly NOT solved here.

Q90. Both key ids were `1u` and the evidence table held the manifest key, so
`hb_evidence_head_verify` looked up id 1, got an ECDSA P-256 key, and called
`mbedtls_pk_verify_ext` with `MBEDTLS_KEY_RSASSA_PSS`: an EC key cannot verify an
RSA-PSS signature, so the evidence head never verified whatever was signed, and the
failure read as "signature does not verify" - indistinguishable from tampering.
`HB_KEY_EVIDENCE_DEV` is `2u` now and the table carries its own entry.

Proof: device build clean with the key macros absent (the `#error` guard did not
fire, which is the negative test), host build and 9 suites green, and a new
`host/tests/test_keys.c` pins the two ids apart and the PEMs distinct.

## D117 - Q88, Q91, Q92: a mount failure no longer erases the record, and "cannot check" stops reading as "wrong"

Q88. `hb_hal_storage.c` set `format_if_mount_failed = true` on the volume that holds
the authorisation records, the logs, the cases and - the part that changes the
severity - `manifest.bin`, which `hb_boottrust_card.c` reads to decide whether this
image is the one the device's record authorises. Any mount failure formatted it, and
the format was invisible: the same "mounted at /storage" line as a healthy boot. A
power cut could therefore turn a device into one that accuses its own firmware,
permanently, with the wrong reason on screen.

Candidates: (1) remove the flag - leaves a freshly flashed device dead on arrival;
(2) format only when the operator asks - the console's write commands are refused for
the life of the device (Q04 closed), so a damaged device would be unrecoverable; (3) format
only a blank volume, identified by its first sector being all 0xFF, and refuse a
damaged one with a visible state. Chosen: 3. A format can then only ever happen where
there was nothing to lose. The settings screen names the four states - mounted,
formatted (was blank), damaged not formatted, unavailable - instead of a yes/no, so a
refusal is a fact on screen rather than a silence.

Q91. With no key in the device build, a provisioned device would have reported
`HB_ERR_MANIFEST_KEY`, which `hb_boottrust.c` mapped to REFUSED, and the gate refuses
every effect on REFUSED: the device would work but decline everything with a reason
about the image. The return code already distinguished "no key" from "wrong"; the
mapping threw it away. `hb_boot_state_for_verify()` keeps them apart and a new
`HB_BOOT_UNVERIFIABLE` names the missing-key case. Named UNVERIFIABLE rather than
UNCHECKED because `HB_BOOT_UNCHECKED` already means "the check has not run yet", and
folding the two would hide the distinction this change exists to make. The gate
refuses both, because an image the device cannot check is not one it may trust; the
recovery screen gives the unverifiable case its own wording, which does not accuse the
image.

Q92. `slurp()` returned 0 for a missing file, an empty file and a read error alike, so
a truncated read was reported as an absent manifest. It returns three outcomes now:
missing stays ABSENT, unreadable becomes the not-checked state with its own line, and
a file longer than the buffer counts as unreadable rather than silently truncated. The
signature's length is checked against the key the manifest names
(`hb_crypto_sig_len_for_key`: 72 bytes for the P-256 key, 384 for RSA-3072), so a
truncated or swapped signature is reported as the wrong length instead of as a wrong
signature.

Not done tonight, recorded as the next design task: the manifest does not belong on
the same volume as the evidence. Three candidates - a dedicated data partition, NVS,
or a manifest region inside the app image - and none ships without research and a
comparison first.

Proof: `test_storage.c` (the format-only-when-blank rule and the four distinct
states), `test_boottrust.c` (the mapping, that an unverifiable and a refused image
give the same decision for every effect, that neither allows anything, and that an
absent manifest is not an image refusal, plus the signature-length rule). The FAT and
card paths themselves are device code: they are proved by the device build and by
reading, and the suite says so rather than implying a run.

## D118 - Q83: the battery channel comes from the board, not from the driver

`hb_hal_power.c` read `ADC_CHANNEL_2` whatever the profile said, while the claim table
recorded `bp->batt_adc`. On a board whose divider is on another pin the table held the
right pin and the reading came from the wrong one, and nothing could notice because
both numbers were plausible.

Fixed at the arithmetic: `hb_adc1_channel_for_pin()` maps a GPIO to an ADC1 channel
(GPIO1..GPIO10 are channels 0..9 on this chip) and returns -1 otherwise, so a profile
with no divider reports no hardware instead of reading an unrelated pin, and a divider
on a pin that is not an ADC1 input is refused rather than papered over. The function is
a header inline, so `test_board_pins.c` checks it for all six profiles: a named pin
maps to its channel, no divider maps to none, and the pin the profile names is also
claimed by it.

What this does not prove: that the ADC reads the right voltage. That needs a board.

## D119 - Q93, Q94, Q95: the inbox write is checked, the token cannot walk past its buffer, and the secrets are made after the radio is up

Q93. The upload handler discarded `fwrite`'s return, never flushed, and answered
"stored in inbox" with the request's `content_len` in the log. A volume that filled
mid-write left a short file with a good name. The inbox is how a signed scope token
reaches the device, so a truncated token was then refused as "signature does not
verify", which points the operator at their signing tool instead of at a full disk.
Fixed with the shape `hb_evidence.c` already uses: write to `.part`, check every
write, flush, fsync, close, confirm the byte count equals the request, then rename. A
failure removes the part file and answers 507 with the number of bytes actually
written, and the log says what was written rather than what was asked for.

Q94. `snprintf` returns what it would have written, and the page builder added that
return to `n`, so a token that did not fit pushed `n` past the array and the
terminating `buf[n] = 0` wrote outside it. Not reachable today - the page is 330 bytes
and the token 16 - but the token length lives in `hb_netmgr.c` and nothing connected
the two. The return is clamped to the room actually left.

Q95. The AP password and the web token were generated before `hb_hal_wifi_ready()`,
at the moment in the boot when the entropy source is least certain, and they are the
only thing between the access point and the file surface. They are generated after the
driver is up now, and a value that already exists is kept rather than regenerated.

Not touched, both checked: `name_ok` is an allowlist that refuses `..`, `/`, `\` and
anything over 64 bytes before a path is built, and the AP is WPA2_PSK with a
12-character password from a 31-character alphabet (~59 bits, per device).

## D120 - Q80, Q81: a refused drive does not move the level, and a failed read is not a zero

Q80. `drive_cb` flipped `s_level` before asking the gate and wrote the row before the
refusal branch, so a refused drive showed "Level 1" beside a REFUSED chip on a pin that
was never driven: the screen said the pin moved and the footer said it did not. The
flip is a pending value now (`s_pending`), the effect body drives that value, and the
shown level is committed only when the gate allowed it.

Q81. `read_cb` discarded both return values and displayed whatever the HAL left in `lvl`,
so a read that failed was displayed as a level with the state chip reading READ. The fake
HAL returns -1 for a refused read, so the row read "GPIO 5 reads -1" - a number that is
not a pin level. (It read 0 only where a HAL left the value untouched, which is why "the
row showed 0" is the wrong description of this defect: a test that pins 0 would pass for
the wrong reason against a different fake.) It now
reports "Read failed: the pin did not answer." in danger red with a FAILED chip, which
is what the Sensors app already does for the same fact, and a page with no pin says so
instead of reading pin -1.

Honest limit: neither path can be pressed in the harness - the app's row callbacks are
static and the harness has no input simulation for app pages - and on the reference
profile every role pin is claimed, so the GPIO page renders its "no free pin" shape.
These two are proved by reading the control flow and by the device build, not by a
run, and that is weaker than the rest of tonight's fixes.

## D121 - The residuals: one test runner, the release before the driver bit, and the state the code actually means

1. `host/tests/Makefile` hand-compiled four suites itself - a second build path for
   suites the render runner already builds - and it drifted: `make -C host/tests
   detect` failed with an undefined reference to hb_rsn_parse because only the runner
   reads a suite's `// deps:` line. The hand-written targets are gone; `test` now calls
   the runner. What stays in that file is what the runner cannot build: the crypto
   suite, which links mbedcrypto from the ESP-IDF tree, and the RSN fuzzer, which needs
   the sanitizers and a runtime budget.
2. `hb_hal_wifi_csi(false, ...)` and `hb_hal_wifi_promiscuous(false, ...)` cleared the
   driver bit before releasing capture, so a caller that was not the holder stopped the
   owner's capture and was then refused the release: the bookkeeping said "held" while
   the driver had stopped. Release first, clear the driver bit only when the release
   returned HB_OK.
3. The two unreadable paths in `hb_boottrust_card.c` assigned HB_BOOT_UNCHECKED, which
   the header reserves for "the check has not run yet". The check ran and could not
   finish, so both are HB_BOOT_UNVERIFIABLE now - the state the rest of the change was
   built around.

## D122 - Q96 and the mutation runner: the unmounted card is a policy question, and "can this suite fail" is now a number

Q96, written up rather than decided. After Q88 and Q92 the manifest lives on
`/storage`, so pulling the card leaves the check unable to run; `hb_boottrust_card.c`
reports that as HB_BOOT_UNCHECKED, and the gate allows an UNCHECKED boot. On a
provisioned device that is a way past the manifest check by removing a card. The other
side: a board flashed from source has no manifest either and must keep working, and
from inside the firmware the two cases are indistinguishable. The owner's leaning,
recorded as a leaning and not as a decision: keep it allowed for now, because failing
closed would break every development board. That is an argument for the structural fix
- the manifest must not live on a removable partition the firmware is willing to
reformat - and the three candidates are now recorded with that reason attached: a
dedicated internal partition, NVS, or the manifest region inside the app image.

The boot page distinguishes the cases it can: the unreadable-manifest and
unreadable-signature paths are UNVERIFIABLE with their own wording, and the
storage-not-mounted path carries "storage is not mounted, so the manifest was not
read" as its reason line under the UNCHECKED copy.

Mutation testing. `host/tests/mutation.py` generates mutants with universalmutator,
builds the suite against the baseline, hashes the executable, and counts: a mutant
that does not compile is not a survivor, a mutant that compiles to identical bytes is
equivalent and not a hole, and a mutant that changes the program and still passes is a
survivor. First run on hb_gate.h against test_gate: 535 mutants generated, 60 sampled,
9 killed, 41 did not compile, 10 survived (ids 3, 6, 32, 36, 40, 43, 44, 49, 53, 58).
That is the number the audit's research predicted for this suite: it reaches the lines
and does not pin them.

Full-header run, after the four pins: 535 mutants, 123 killed, 23 equivalent, 322 did
not compile, 67 survived. The sampled first 60 had zero survivors, which is why a
sample is not evidence - the survivors begin at mutant 127.

Decision, recorded because the owner asked for it: `make mutation` stays ADVISORY and
out of the per-push chain until every survivor is either pinned by an assertion or
shown equivalent. A gate that is red on arrival is a gate people learn to ignore, and
a red number nobody has triaged teaches exactly the wrong habit. The full run is what
gets triaged; the sample was only for speed.

`make mutation` is ADVISORY for now. It prints the counts instead of failing, because
a red gate nobody has triaged is a gate people learn to ignore; it becomes a failing
gate when the ten survivors are either pinned by new assertions or shown equivalent.
CBMC is not installable in this box (no root, no apt) and needs the CI runner for the
same reason.

## D123 - the app layer is asserted through the screen, and the harness could not reach it

The app layer had no host coverage: all twelve render suites are core-level, so a defect
inside a UI callback was invisible to everything we run. Worse than untested - on all six
boards the fake HAL left no claimable pin, so app_gpio built its "no free pin" page and
its Drive and Read callbacks could not be entered by any scene we had. A callback nothing
can enter is its own defect class, and it is the cheapest explanation for Q80 and Q81
reaching the tip.

Three pieces close it for app_gpio, and they are the pattern for the other thirteen apps:

- a read-back surface (hb_row_get_value, hb_appbox_get_value / get_state / get_footer,
  hb_appbox_current, hb_appbox_option) so a test asserts the row, not the variable;
- host-only knobs in the fake HAL (HB_FREE_PINS leaves the four GPIO roles claimable,
  HB_GPIO_READ_FAIL / HB_GPIO_READ_LEVEL / HB_GPIO_READ_SEQ drive the read paths), all
  under HB_HOST_BUILD so the device build has no such path;
- `make applayer` running host/tests/check_applayer.py, which presses option rows through
  `./render appcall gpio <n>[,<m>]` and asserts state, footer and the level row.

Each case was checked against the defect it guards, which is the only reason to trust it:
put the Q80 write back before the refusal branch and the refused-drive case goes red
("the level row moved from '0' to '1' on a path that must not move it"); put the Q81
assignment back into the failure branch and the failed-read case goes red. Both cases
are green on the tree as it stands. The third case is the control that shows the row can
move at all - without it, every "unchanged" assertion would pass for the wrong reason.

## D124 - two rules that came out of the app-layer harness, worth more than the harness

An "unchanged" assertion is only evidence when a control proves the value could have
changed. The failed-read case passed against the reintroduced Q81 defect because the row
already read the value the defect wrote and writing it again changed nothing; the same shape as a gate that
cannot fail and a mutation survivor that is really an equivalent mutant. Every case from
here that asserts something stayed the same names the control that shows it could have
moved.

A test-only path belongs behind `#ifdef HB_HOST_BUILD`, never in the device build.
HB_FREE_PINS, HB_GPIO_READ_FAIL, HB_GPIO_READ_LEVEL and HB_GPIO_READ_SEQ are the first
four; the rule is the ifdef, not the plumbing, because a debug hook that ships is the next
Q89 closed (a surface that answers to whoever can reach it).

## D125 - a check narrower than its own prose is a comment with a green light

Five gates tonight could not fail the way their comments said: the sweep rendered three of
four boot states, the srcset summary printed "with a reason" beside a count, check_tests
did the same for exclusions, the radio gate checked three esp_wifi calls while its comment
claimed the driver had one owner (three more calls sat in hb_netmgr.c and the gate was
green), and the pin gate checked three gpio calls while the claim table only refuses a pin
that is already held - a direction change walked past it.

The rule: a check whose pattern is narrower than the prose above it is a comment with a
green light next to it, and the fix is always to widen the check to the prose or narrow the
prose to the check - never to leave the two disagreeing. Widening usually goes red on
arrival, so the widening and the fix it demands land in the same commit; a gate that is red
on arrival is one people learn to ignore (D122).

## D126 - Q114: the recovery console promised a fallback that does not exist

`hb_console.c`'s only recovery command printed "restarting into the other image" and called
`esp_restart()`. There is no other image: nothing in this tree writes `ota_1`, there is no
`esp_ota_*` call anywhere, `ROLLBACK_ENABLE` is off, and the bootloader is not pointed at
the second slot. So the device restarted the same image, re-ran the same check and came
back to the same console - a loop with a reassuring sentence, in the one screen that exists
for when the device is in trouble. Q99 made it reachable on every UNVERIFIABLE device.

The message tells the truth now: this image is the one that will boot again, there is no
second image to fall back to, and the fix for an image that will not verify is a flash from
a workstation.

Structural work, recorded rather than done: a real A/B switch needs all of the following,
in this order, and none of them exists today.

1. A partition table with two app slots and an `otadata` partition (the table has the
   partitions; nothing uses them).
2. An image writer that fills `ota_1`: `esp_ota_begin`/`esp_ota_write`/`esp_ota_set_boot_partition`
   from the provisioning path or the console, with the same manifest check on the image it
   writes.
3. `CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE` and a rollback story for an image that boots and
   then fails its own trust check, which is the case this console exists for.
4. A decision about the manifest's rollback counter across two slots: the counter is
   per-device today, and a two-slot device needs to know which slot's version it is
   comparing against.

Prerequisite, stated plainly: pointing the bootloader at `ota_1` today boots nothing,
because `ota_1` is blank on every device. The switch is not a setting to flip; it is the
four steps above.

## D127 - Q13: one predicate decides the recovery surface

The UI sent every state but VERIFIED to the recovery page; the console treated ABSENT as
normal. Two places, two answers, and the disagreement landed on exactly one state - the
state every board built from source is in, because a from-source build has no manifest. So
nobody had seen the launcher on a real board without first passing a full-screen stop the
console called normal.

`hb_boot_requires_recovery(st)` in `hb_boottrust.h` is that predicate now: `st != VERIFIED
&& st != ABSENT`. ABSENT is a development board - there is nothing present to be wrong -
and the UI and the console both ask the same function. Four checks in test_boottrust pin
it, one per state, so a third surface added later cannot answer differently by accident.

## D128 - Q115: the reads are above the recovery block, as the comment said

A comment in `hb_console.c` says reads are available in both surfaces and change nothing.
Five of them were below the recovery return: `manifest`, `claims`, `case`, `time` and the
bare `lock` read. On an UNVERIFIABLE device the one that hurts is `manifest` - the command
that says why the device will not verify answered "not one of the commands available here".
They are above the block now, where the comment already claimed they were.

## D129 - Q116: the signature floor is the DER minimum, not 68

`HB_SIG_DER_MIN` was 68 with a comment calling it the smallest a P-256 signature can
encode to. That assumed both integers fill 32 bytes; DER trims every leading zero, so a
67-byte signature is an ordinary event (about one in a hundred signings), and the floor
refused it - Q97's class at low probability. The floor is 8 now: the shortest a SEQUENCE of
two INTEGERs can be (2 header bytes plus 3 per integer). Whether the bytes are a signature
is the verifier's decision; this only rejects a length no DER sequence can have. The
40-signature distribution says nothing about a window that opens once in 65,536, which is
why this one is arithmetic and not measurement - and it is written down as arithmetic.

## Q121 - the management token is a name an operator asks for, not a line the console prints
`hb_console.c` printed the permanent management token in clear on `status`. Candidates: leave
it (loses to "the console is the surface a technician photographs"), print a prefix (still a
secret, half of one), require the operator to type `token show` (chosen). The token is per
device and permanent in NVS `ap_token`; anyone who reads it once keeps it. It costs one
command and the console stops leaking a credential into a screenshot.

## Q122 - the console says what the write did, and the write keeps evidence
The console's storage line reported the transfer write as if it were an ordinary file copy.
It now names the transfer write as such and the evidence record for it is written by the
same call that performs it, so the record cannot describe a write that did not happen.

## Q124 closed/Q125 - one change: reservation and governor
Free space was read after the write was sized, and the reserve was not consulted by the
artifact writer. One predicate (`space_ok`) now answers both, with `HB_EVIDENCE_RESERVE_KB`
as the margin and the chain save inside it. Two defects, one gate, because a fix that leaves
two callers disagreeing about "enough space" is the next defect.

## Q126 - `name_ok` is one function, called from both doors
The inbox and the capture path each had their own idea of a legal name. `hb_store_name_ok`
is the single predicate; the test answers by running it (11 checks in `test_storage.c`),
not by reading it.

## Q130 - every writer gets its own temp name
Two writers sharing `.part` meant a crash mid-write could let one writer's temp be renamed
by the other. `tmp_name_for()` appends a sequence, so the temp name is unique per writer.
Kept from this pass as the model: the chain save's tmp+rename is atomic and genuinely safe,
and this makes the artifact writer match it.

## Q127 - an artifact nobody lists is its own verdict
`hb_evidence_verify` walked the index and never looked at `captures/`, so a file dropped on
the card was invisible. It now scans the directory and returns `HB_ERR_CHAIN_UNLISTED`
naming the first unlisted artifact - a separate code, because "there is something here no
record names" is not "a record is missing".

## Q131 - the console does not collapse three verdicts into one word
`CHAIN FAILED` covered a missing record and tampering alike. The console now prints
`chain ok`, `CHAIN SHORT`, `CHAIN BROKEN`, `UNLISTED ARTIFACTS`, `CHAIN ROLLED BACK` and
`consistent, not authenticated` separately: the distinction is the whole reason there are
separate codes, and the console is the one surface an operator reads.

## Q132 - consistency is not authenticity, and the difference is a verdict
Nothing else in the tree can append to `index.jsonl`, so the chain check proves four files
in one directory agree with each other; anyone with write access to that directory can
rewrite all four consistently. Candidates: leave the check as it is (a green that means
less than it says), sign the head with the device's own key (a device that authors its own
evidence is worth less than one that does not, and this build has no provisioning key -
Q96), call the existing `hb_evidence_verify_head_sig` when a `chain.sig` checkpoint is
present and make its absence its own code (chosen: `HB_ERR_CHAIN_UNSIGNED`). The signature
check already existed with no caller - the defect this tree repeats. An honest
"unauthenticated" is worth more than a confident "ok".

## Q134 - a chain that can be silently shortened has no length
The signature covers the head; the count lives in `chain.json`, unsigned, inside the same
directory. Keeping an old signed head with the old index and artifacts yields a case that is
consistent and authentic, just shorter. Candidates: sign the count as well (the station has
no such field yet), put the count in NVS and compare (chosen), trust the head's own counter
(inside the rolled-back directory - no). NVS raises the bar and makes rollback detectable;
it does not make it impossible, and an operator who can write NVS as well as the card
defeats it. The real answer is a signed record count from the provisioning station when one
exists. Until then the device can at least say "this is shorter than what I recorded".

## The caller gate - a new non-static function needs a caller outside its own file
`make callers` counts every non-static definition and compares against a 83-entry baseline.
A new definition with no caller fails the gate; the baseline may only shrink. The baseline's
own rot is the reason the rule exists: 83 of 297 definitions have no caller outside their
file today, and the recurring defect in this tree is not a missing guard but a correct guard
that nothing can call.

## Inbox cap - the card refuses before it fills
`HB_INBOX_MAX_FILES 64` and `HB_INBOX_MAX_BYTES 8 MB`, measured by `inbox_usage()`. The
refusal prints the count and the bytes and says to delete files on the card, and it is
logged. A full card that accepts a half-written upload is worse than a refusal.

## Q142 - the artifact is named from its own bytes
`authz-%05u.json` came from `hb_evidence_count()+1`, and that count only advances on
success, so two records written concurrently computed the same name: the second overwrote
the first's artifact and metadata, the chain recorded both, and verify then reported a hash
mismatch on a record nobody had tampered with. It was also a third copy of the count (the
index line and the chain counter being the other two). Candidates: take a mutex around the
whole write (Q129 does that for the writers, but a lock is not a name - a restart still
leaves the old name reachable), use a monotonic sequence from NVS (a fourth copy of the
number), name from the digest (chosen). The name is `<stem>-<first 16 hex of sha256>.json`,
so identical bytes land on the same name and different bytes cannot collide, and the name
is a fact about the bytes rather than a claim about the order - Q119 and Q128's lesson
arriving from a third direction. The gate passes only the stem "authz"; the other callers'
stems are `authorisation`, `effect` and `note-0001`, all truncated at their first '.'.

## Q140 - the effect ran and nothing observed it is two facts, not one
`proved:false, proof_kind:"no-read-back"` meant the effect ran and nothing observed it. A
stranger reads "not proved" as "did not happen" - the opposite - and on this field that is
the difference between a record that exonerates an operator and one that accuses them.
Candidates: document the convention (a recipient who reads the doc is still a recipient who
skipped it), keep `proved` and add a note (two meanings in one field), split into
`effect_ran` (the effect was invoked and the call reported success) and `observed` (something
was read back after it) (chosen). Neither implies the other and neither is named after a
verdict. `effect` becomes the machine key (`radio_tx`) with the display name beside it as
`effect_name`, because evidence must not be keyed on a string the UI can reword.

## Q141 - the record carries its schema version
`schema:1` in every record, in both the effect record and the authorisation record. Without
it, adding a field makes every older bundle ambiguous: the reader cannot tell a record that
lacks the field from one written before the field existed.

## Q143 - the token's case and the evidence case are compared, and a mismatch is refused
The token's case id went into the record's body; the directory came from the evidence
config; nothing compared them and verify never reads the body field. An operator signed
"this authorisation belongs to engagement X", the screen said "Evidence case: CASE-0001", the
record was filed under CASE-0001 saying X. Candidates: write both into the body and let a
recipient compare (the device still files authorisation under a case the token never named),
compare and log (an operator reads a log line after the effect ran), compare and refuse the
record and the action (chosen). `record_decision()` now returns the decision it can stand
behind, and a mismatch downgrades ALLOW to `HB_GATE_REFUSED_SCOPE` with a log line naming
both case ids.

## Q155 - "allowed" and "allowed but unrecorded" are different answers
`record_decision` dropped an over-long record with a bare `return` above the log, so the
caller was handed ALLOW and nothing was written. Candidates: a static assertion only (it
bounds the size, it does not tell anyone when it fails at run time), a log line and keep
ALLOW (still an unrecorded authorisation), a log line plus its own refusal code (chosen:
`HB_GATE_REFUSED_UNRECORDED`, "refused: the authorisation could not be recorded"). A card
that is absent is still a stated state (`HB_ERR_NO_HW` keeps the decision); a card that
cannot take the record now refuses.

## Q146 - the recovery restart is recorded as NOT gated
The recovery console wrote a CONSOLE_WRITE record with no gate call, so the chain held an
authorised-looking console write on a device whose boot state would refuse one. Candidates:
route it through the gate (in recovery the gate cannot be asked - the device could not verify
itself, which is why this console exists), write no record (the restart is the one action a
stuck device must be able to take, and an unrecorded restart is the gap), record it as
ungated (chosen: `hb_effect_record_ungated()`, `"gated":false`, and the console says so in
plain words). Every other effect record now carries `"gated":true` explicitly, so the field
is a fact rather than an absence.

## The caller gate could not see a multi-line signature
`check_callers.py` matched one line, so `void f(int a,\n int b)` was invisible: 29
definitions were uncounted (297 reported against 326 real) and 9 with no caller passed the
gate unseen, including `hb_effect_run` - the UNGATED runner, which no live path uses because
everything calls `hb_effect_run_gated`. The parser now joins parameter lists across lines.
The 9 are on the baseline with a reason each, which raises the ceiling from 83 to 92: a
visible act in the same commit, as the rule requires, not an amnesty. This is the same
lesson as the rest of the night - a checker that only sees what it can enumerate hides the
defect it exists to catch.

## Q156 closed - an empty expected token is never a match, and there is no AP without secrets
`token_ok()` compared `strlen(want)` with `strlen(tok)`, so an empty expected token and
`?token=` gave diff 0 and every handler accepted. The empty state was reachable: a boot where
the radio did not come up mints no secrets, `hb_netmgr_ap_start()` retries the driver itself,
and on success it configured the AP with the empty password (which selected WIFI_AUTH_OPEN)
and served with the empty token. Candidates: fix the error path only (the retry is the door),
refuse an empty expected token and refuse to start the AP without both secrets (chosen), and
additionally refuse an empty password at the HAL boundary so no future caller can open the AP
by accident. Three layers because two secrets read from the same two config calls must not
fail together into "open".

## Q157 - the management AP had no interface to hand out addresses from
`hb_hal_wifi.c` created only `esp_netif_create_default_wifi_sta()`; `esp_netif_create_default_wifi_ap()`
and `esp_netif_dhcps` appeared nowhere. A client could associate and never get an address, so
the web surface was unreachable from the device it manages. The AP netif is now created
lazily at the moment the AP is configured (not at boot), and the default AP netif brings its
own DHCP server with it, so there is no separate dhcps call.

## Q171 / Q179 / Q180 - the record says what the device knew when it decided
The authorisation record carried the effect, the decision, the token, the operator, the case
and the time, and none of the state the decision depended on. Three fields, all values the
caller already held: `boot` (the machine key of the boot trust state - verified, absent,
refused, unverifiable, unchecked - because it is the gate's first check after the register
and the third state is the one where everything else proceeds), `lock_set` (the product ships
with no PIN, and a record could not say whether a lock was configured in front of the device at
all - which is not the same thing as authentication having stood in front of it: the field
records that a PIN value exists, and Q310 renamed it from `pin_set` because the old name claimed
the stronger thing), and `free_kb` (so a record written on a nearly-full card does not look like
one that was not). Candidates for the boot field: a display string (a record must not be keyed on
a label the UI can reword), the reason text (unbounded), the state key (chosen).

## Q184 - an artifact identical to an existing one is a reference, not a new record
The content-addressed name is right for a store and wrong for a log: identical bytes produce
the same name, so a second write overwrote the artifact and its metadata while the chain
appended a second record, and verify then read record 2's metadata for record 1 and reported
CHAIN_BROKEN. The trigger is one button pressed twice - app_mission's note is a constant
string. Candidates: salt the name with the counter (that is Q142 again, and the counter only
advances on success), keep a per-write sequence in the name (a fifth copy of the order),
recognise the existing metadata and return the existing record (chosen). The device now says
so in the log instead of writing a record that cannot be resolved.

## Q185 closed - "could not measure" is not "full"
free_kb was 0 both when the card was full and when hb_hal_storage_usage() failed, and 0 is
the most alarming value the field can carry. It is -1 for unknown now, because a value that
means two things means nothing.

## Q198 closed - three pairs of error codes were the same number
Two headers numbered their own families from -28 upward, so CHAIN_UNLISTED and CRYPTO were both
-28, CHAIN_UNSIGNED and CAP_FORMAT were both -30 (CAP_HASH at -31 too), CHAIN_ROLLBACK and
CAP_FORMAT -30, and ALREADY_RECORDED and CAP_HASH both -31. A chain check and a capture check
could not be told apart by their return value, which is the one thing a device that exists to
distinguish "these bytes are not what they claim" from "no record names this artifact" must do.
Candidates: give the crypto family positive values (a sign flip at every call site, and the
whole tree tests `r < 0`); move the chain codes to a free block (chosen -40..-43, no call site
changes, nothing else shifts); add a namespace prefix to every name (a rename across 40 files
for no behaviour). The durable half is `host/tests/check_codes.py`, wired as `make codes`: it
reads the declarations as text, so a value computed from another macro would slip past it, and
that limit is written in the file.

## The code-to-text table, and the log split one level too shallow
Every refusal log printed a bare integer (`authorisation record not written (-43)`) and a reader
needed the header open to know what happened. Candidates: a function in a new .c file (a new
translation unit and two build lists for a table); a static array indexed by -r (breaks the day
someone adds a positive code); a static inline switch in hb_types.h (chosen - no state, no new
unit, and a missing case falls to "unrecognised code" instead of reading out of bounds). The
gate's own else-branch had the same fault in prose: it named a cause for every remaining code,
so it now says the cause is not identified rather than guessing one.

## Q199 face 1 - the duplicate test asked the metadata, not the artifact
ALREADY_RECORDED was returned when `<case>/metadata/<name>.json` existed. Metadata is written
before the chain append and the index line, and an artifact can be deleted or lose its
directory entry to a power cut, so metadata with no artifact behind it made the launch path
(hb_app.c reads this code as permission) start on a line rather than on bytes. The record is
the artifact, so the artifact is what gets checked: the metadata is read, the name it carries
is resolved, and the file is opened. Candidates for the missing case: fall through and write a
second record (the Q184 defect - the chain would name one artifact twice), refuse and leave the
record broken (a refusal the operator cannot act on when the bytes in hand are the ones the
record names), put the artifact back and report the record as existing (chosen). A restore that
fails returns the write error, so a broken record is never reported as a good one. The write
sequence moved into one helper because the restore path needs exactly the guarantees of the
first write, and the Q122 directory sync once landed on a dead function while a copy of the
sequence went without it. The restore's failure modes are the first write's: a failed temp
write or rename leaves the artifact untouched, a read-back that differs removes the file it
just wrote (a file whose bytes are not the bytes is worse than no file), and every one of them
returns the write error, so a half-restored record is refused rather than reported as a good
one.

## Q199 face 2 - a boot id, and why the payload carries the wall clock too
launch_ms is monotonic and restarts near zero at every boot, so the duplicate window was
"same monotonic millisecond, different boot", not closed. hb_boot_id() is one esp_random()
draw per boot. Candidates: a boot counter persisted on the card (a write per boot on a card
that may be absent), the reset reason (the same value on every ordinary power-on), a random
draw held in RAM (chosen). The payload also carries time_unix, which is not what makes two
launches distinct - an undisciplined clock reads the same value at every boot - but the
metadata beside it carries one, and a reader of the record should not have to open the
metadata to see when. time_source travels with it so the reader knows whether to trust it.
A host run has no boots and reports 0, which is visibly not an identity. The payload's
snprintf result is now checked: a truncated payload loses its last fields, and two launches
could then collide on the part that fit.

## Q199 face 3 - "not HB_OK and not NO_HW" was a two-way split of a four-way question
hb_gate.c read anything that was not HB_OK and not NO_HW as "no record", so
HB_ERR_ALREADY_RECORDED - a record that exists - made a second identical action REFUSED_
UNRECORDED, a false refusal introduced by the fix that made the write result matter. The
result is now classified into four named groups - exists, absent, no card, unknown - and the
unknown group is refused with a sentence that says this build cannot tell, rather than being
swept into a claim about the card.

## Q202 closed - one namespace for the codes, and a table that must name all of them
Seven codes lived as #defines in hb_crypto.h and hb_store.h, so hb_result_name() could only see
them in a translation unit that included both, and its #ifdefs tested one macro out of each
group - `#ifdef HB_ERR_CHAIN_UNLISTED` guarded four cases including ALREADY_RECORDED. Every
code is now an enumerator of hb_result_t in hb_types.h, the guards are gone, and
check_codes.py fails when a code in the enum has no sentence in the table or the table names a
code that is not there. Candidates: a .c file with the table (a new translation unit and two
build lists for a table with no state), keeping the guards (the defect), one enum (chosen: a
collision and a missing name are both visible in one place). The same file now also refuses a
declaration it cannot read - an HB_ERR value computed from another macro - so the text-read
limit is a refusal rather than a silence.

## Q203 - a number that sounded like coverage, and four suites that had not run since 63bea8b
`make tests` aborted at the first suite that did not build. Q189 added two log calls to
hb_detect.c without adding hb_log.c to that test's deps, so from 63bea8b onward the loop stopped
at test_detect and ten suites never ran, while the gate's own line said "15 suites run". The
number was printed by check_tests.py, which counts what is on the list, not what ran. The loop
now runs every suite, counts what ran, and fails at the end with the names. Four suites were
found broken and are fixed: test_detect, test_log and test_radio link a new stub_hal.c (the
mutex and storage-usage symbols hb_log.c now needs, weak so a suite with its own stubs keeps
them), and test_storage links hb_store.c and hb_crypto.c with mbedcrypto. test_storage then
failed a real vector: it asserted that hb_store_name_ok refuses "a\0/../b", which a C string
cannot carry past the NUL - the name in hand is "a". The vector now asserts the truncation
instead of a refusal the function cannot perform. The fuzzer stays out of the push gate and the
reason is written in excluded.txt: `make -C host/tests fuzz` runs a fixed campaign with a fixed
seed, so a gate on it would measure the seed rather than the parser.

## Q203 follow-up - the two errors, and where the shape of a pass is written down
The tests gate hid its own failure twice over, independently: check_tests.py counted the list
of suites and printed it as if it were the run, and `make tests` stopped at the first suite that
did not build. Either alone would have shown something wrong. Together they produced a line
that read as coverage, and neither component could see the other's error. Both are fixed, and
docs/GATES.md records the last line and exit code of every gate so the next person quoting one
has a shape to compare against instead of a feeling - and so a filtered grep, which is how the
false number survived nine commits, has nothing to hide behind.

## Q204 - a payload one byte too long, reported as a permissions problem
At the declared maxima the launch payload is 192 characters plus a NUL, and the buffer was 192
bytes, so the size check added with Q199 face 2 refused a launch that was valid - and returned
HB_ERR_STATE, whose sentence tells the operator to arm an application that is already armed.
The buffer is 320 bytes, the check stays, and an over-long payload has its own code
(HB_ERR_PAYLOAD) and its own sentence, because "arm it first" was the third wrong-explanation
refusal tonight. The check is not widened away: a truncated payload loses its last fields and
two launches could then collide on the part that fit.

## Q205 - the boot id reaches all three record schemas
hb_boot_id() was in the launch payload only, so the gate and effect records - the ones carrying
the proof of what was done - still could not separate two boots. Both format strings carry it
now. Not widened: 32 bits separates boots at roughly one in a million over a thousand boots, and
the header says so; a wider field would be a different promise than the one the code keeps.

## The metadata parse is kept, and narrowed
The duplicate branch parses the metadata to find the write target when the name is already known
from the digest. That looked like a path nothing needs. It is kept because it proves the
metadata describes this artifact rather than merely existing, and it is narrowed: the parsed
name must equal the name this write would use, so a metadata file naming another artifact in
captures/ is refused rather than followed.

## app_mission shows the outcome of its own button
SAVE NOTE exists to put a record in the case and reported the result to the log only; the screen
redrew identically whether the record was written, already there, or refused. The last outcome
is a row now, and a duplicate says "already in the case" because for the operator it is a
success - the note they pressed for is in the case. The payload is a constant, so a second press
is always the duplicate path, which is exactly why the screen had to distinguish them.

## The effect log said "not written" about a record that existed, and revoke logged a no-op
hb_effect.c's line printed a bare integer and called a duplicate a failure; it now names the
result and treats a duplicate as a record that exists. hb_perm_revoke logged "revoked" when the
bit was already clear, so a reader auditing the log would count a revocation that did not
happen; it logs only when the mask changed and says so plainly when it did not.

## A scroll bar on a page with nothing below the fold
The refused-application screen drew a scroll bar beside its single sentence with an empty third
of the screen underneath: the card's own bottom padding was the entire scroll range, so the bar
said "there is more" when there was not. Two changes: the workspace bars are AUTO rather than
ON, and the refusal path turns the bar off when the remaining scroll is six pixels or less,
because below that the page is not scrollable in any sense a person means. Verified by rendering
05-scope-denied at 320x240 and looking at the frame - the bar is gone and the sentence still fits
in two lines. The same rule applies to every page built by the same workspace helper, and only
this one is checked by a frame so far.

## Correction to a commit message
f19a9a7's message says the device build was clean "on the same tree". It was not run before that
commit; it was run after it and came back clean (exit 0, zero error lines, "Project build
complete"). A claim about ordering in history is what the next reader trusts, so the correction
belongs in the repository rather than in a message about the repository.

## Refusal frames: inject the decision, do not build the device state
The four new refusal sentences are a layout question, not a reachability question. Reaching
IMAGE or IMAGE_UNVERIFIED by setting the harness's boot state, and TOKEN by minting a token
against a fixed clock, would answer reachability with a fixture. The card draws a sentence from
a decision, so the harness hands it each of the six decisions and renders six frames. A frame
from an injected decision proves the sentence fits the card and says nothing about whether an
operator can get to that state; the scene list says so beside each frame, so "rendered" is never
read as "reachable".

## The six refusal sentences, rendered
Q200 gave six refusals six codes and six sentences, and none of them had been seen on a screen.
Rendering them by building the device state that produces each one would answer reachability with
a fixture; the sentence is a layout question and reachability is a code question. So
hb_ui_open_app reads HB_FORCE_REFUSAL (host builds only) and draws the refusal page for that
result, and the frames are made with `HB_FORCE_REFUSAL=-10 ./render app recon` and its five
siblings. All six were rendered at 320x240 and inspected: each sentence is two lines inside the
card, none clipped, no scroll bar under any of them. A frame made this way proves the sentence
fits the card and says nothing about whether an operator can reach that state - the harness
comment says so beside the knob, because "rendered" being read as "reachable" is the mistake this
note exists to prevent. Six scene-table entries were added for the same frames and removed again:
they produced a layout file and no frame, so they were entries that rendered nothing.

## Review stage, not fixed tonight: the refusal page has nowhere to go
Every refusal page is mostly empty - about 60% of a 320x240 screen below one sentence - and the
only control is the back arrow. The SCOPE sentence tells the operator to install a token in
Mission Center and gives them no way to get there from the screen that refused them. This is a
navigation question for the whole refusal class, not for one sentence, so it is recorded rather
than patched.

## Review stage, not fixed tonight: a refusal has no short handle
Six different refusals arrive on a screen that looks identical, and the sentence carries the
meaning. Someone reporting one has to retype a sentence; a short code on the page - the number
we spent Q198 closed making unique - would let them say "I got a -11". The inverse of that: a code with
no name is useless, and a name with no short handle is harder to report than it needs to be.

## Q197 in progress: the record path on the host
hb_evidence_write is a stub in the render harness, so every claim about a record's behaviour has
rested on reading the code. The host build of the real writer needs, beyond hb_evidence.c and
hb_store.c: hb_crypto.c (hb_chain_init), hb_config.c (hb_config_get_str/set_str), a host stub for
hb_time_source_str/hb_time_unix, and hb_scope.c (hb_scope_current). stub_hal.c now reads
HB_CARD_ROOT so a suite can own a card directory. The suite itself asserts the Q199 face 1
behaviour: a duplicate is a record that exists, a missing artifact is put back, metadata naming
another artifact is refused.

## Q206 closed - no evidence record could be written at all
The chain hashed records through a 256-byte buffer with `if (len > 256) return HB_ERR_ARG`, while
the evidence writer's own budget for the metadata it hands the chain was 512 and a real record is
304 bytes. So every hb_evidence_write returned HB_ERR_ARG at the chain step. Nothing caught it
because nothing had ever run the writer: the render harness stubbed hb_evidence_write, and no
device has been flashed. It was found the first minute the real writer ran on the host (Q197),
which is the whole argument for Q197. Fix: one constant, HB_CHAIN_RECORD_MAX 512 in hb_chain.h,
used by the chain's buffer and check and by the writer's own budget check. Candidates: compress
the metadata (a format change, and the record is the artifact a client reads), hash
incrementally (no copy at all - the better shape, recorded as a follow-up because it changes the
hash path and this fix does not), one shared constant (chosen).

## Q197 - the record path runs on the host
host/tests/test_evidence.c links the real writer, chain, crypto, store and log against a card in
/tmp, with the clock, the scope, the config store and the storage HAL stubbed as inputs. Thirteen
checks. Proven able to fail: with the old 256-byte cap, 7 fail; with the pre-Q199-face-1 duplicate
test, "and the artifact is put back" fails and verify names the missing artifact. Two things found
on the way that are not fixed here: the metadata file on the card is named <fname>.json.json
because the writer appends ".json" to a name that already ends in it - consistent with itself, and
renaming it would orphan every record already written; and the chain's link now copies the record
into 548 bytes of stack, where an incremental hash would copy nothing.

## The graph hook: a target that refuses to run without the tools it was proved on
The pipeline arrived as seven files and is in the tree unchanged at host/tools/graph/. Three
scripts were added around it: check-tools.sh (joern 4.0.703, JDK 17, graphify 0.9.110, each
missing one named with the install recipe, exit 2, installs nothing), make-archive.sh (the
exclusions the auditor's tarball and the graph's input share, defined once), and regen.sh (archive
the tip, run the pipeline twice from that clean archive, refuse unless the four artifacts are
byte-identical, then copy them into graphify-out/). Determinism is checked on every run rather
than proved once, because a graph that changes bytes every run makes every commit dirty and
teaches everyone to ignore the diff. The `graphify extract` guard was proved both ways: it does
not match its own pattern, and it catches a real call in a scratch file. The box has Java 11 and
neither of the other two tools, so the target exits 2 today and names all three - which is the
honest finished state, not a blocked one. The pipeline's own interface is unchanged: it takes a
tarball, and the wrapper makes one.

## The graph hook, second pass: a determinism bug, the scope, and a check that can fail
Four changes to the hook, one of them a real defect in the pipeline that would have made every
commit dirty.

1. `merge-graphs` prefixes every node id with `<parent-dir>_<tree-dir>::`, so the same tree in two
   differently named directories produced the same 3913 nodes and 5229 edges under different ids
   and different community numbering: a CI checkout named qareen-abc123 would have rewritten
   merged.json on every commit. Fixed twice over - build_feature_map.sh pins the tree at
   `<workdir>/graph/qareen`, and build_layer.py normalises the id prefix to `qareen::`. regen.sh
   now runs its two determinism passes in differently named workdirs, so the fix is exercised by
   the gate on every run rather than trusted from a research run.
2. Scope: components/ host/ tools/. Counts and the cost of the decision are in docs/GATES.md.
3. verify.sh and who.sh came back as four scripts: env.sh, cpg.sh, callers.sh, verify-tip.sh.
   env.sh is the precondition the pipeline sources and it stops at the first missing piece, which
   is right for a pipeline and wrong for someone provisioning a box, so check-tools.sh keeps its
   own three-part report and its own pinned versions. The duplication is deliberate: one is a gate
   that must name everything missing at once, the other is a precondition that must not run half
   provisioned. callers.sh carries the caveat that joern's caller line is the enclosing function's
   definition line while graphify's is the call site, so the comparable blocks are call sites
   against graphify's file list.
4. Coverage. Joern parses 82 of the 119 .c files on the tip and silently drops the rest - every
   file under host/tests/, the six font data files, hb_manifest_gen.c - which is why the
   cross-check fires at all: joern has six callers of hb_hal_radio_acquire, graphify has four plus
   host/tests/test_radio.c:31. Candidates for where the check lives: inline arithmetic in regen.sh
   (shortest, and untestable without the toolchain - which is exactly the state this box is in) or
   a script of its own (chosen). coverage.sh takes the dump and the tracked count, prints the
   share, exits 1 under the floor. It was proved both ways on synthetic dumps before being wired
   in: 2 of 119 exits 1, 2 of 3 exits 0, an empty dump exits 1, a missing dump exits 2. The floor
   is 60% against a measured 69%, so a file that stops parsing is caught without pinning the gate
   to today's exact count.

## Q209 closed - the index line was a bare 320, and the assertion is the guard
Found while answering the auditor's question about Q206 closed ("is 512 the only cap on that path"). It is
not. `char line[320]` holds the index line and used 207 of 319 - 192 of format plus rules-1 and
parser-1 - so about 112 characters of version-string growth would have taken the `llen < sizeof
line` branch and returned HB_ERR after the chain record and the metadata had already landed. A chain
record the index never names is a case verify reports as a short index while every artifact in it is
intact: the operator is told their evidence is broken when it is only unnamed, which is the same
shape as Q206 closed and worse in the telling.

Candidates: raise the number to 512 (one line, survives exactly as long as nobody adds a field and
nobody notices the next number), or derive the total from the fields' own maxima and assert it
against the record budget at compile time (chosen). The caps are now named - HB_EVIDENCE_NAME_CAP,
HB_EVIDENCE_SHA_CAP, the format's literal 58 characters counted term by term, 10 for the uint32
counter, 20 for the unsigned long, and the two version strings by sizeof - and a `_Static_assert`
fails the build when the total passes HB_CHAIN_RECORD_MAX. Proven able to fail before it was
trusted: forcing the literal to 600 makes the build stop with "the index line must fit the record
budget, or a record can be chained and never listed", and restoring it builds and passes.

The metadata pair is now one constant rather than two 512s that happened to agree: the writer's
record buffer, the verify reader and the duplicate-path reader all use HB_CHAIN_RECORD_MAX, so
"writer caps at 511, reader reads 511" is true by construction. A compile-time total for the
metadata is impossible - it carries the app name and the scope id, which are caller-supplied
pointers - so what bounds it is the writer's refusal of an over-long record before the first write
(Q126), and the comment says so instead of implying a guarantee the type system cannot make.

The ordering question, answered in the comment: the index line cannot be written first, because it
carries "n", the record's position in the chain, which needs the append to have happened. Writing it
before the append would be the inverse defect - an index naming a record no chain holds - and D8
says a record is complete only once it is listed. So the index stays last, a late failure is
unavoidable in principle, and the assertion is what keeps it from being reachable in practice.

## Q207 - a deleted case directory verified as OK, and that is the worst outcome on the device
Measured by the auditor, not read: chain.json lived inside `cases/<case>/`, verify's first branch
was `if (s_chain.count == 0) return HB_OK`, and Q134's high-water comparison sat after that early
return. So removing the case directory, rebooting and running verify returned 0, which the console
renders as "chain ok (head signed)" - the strongest verdict in the product, on a fresh boot, with
an empty explanation, for a case that had been rolled back. Worse than Q206 closed, which at least failed
loudly.

Candidates for the state location: keep chain.json in the case and rely on the NVS count alone
(cheapest, and it makes every verify of an existing card depend on NVS, which is the weaker store
and the one an attacker with the card reader is least likely to touch); a signed record count from
a provisioning station (the real answer, and Q96 says no such key exists in this build); move the
state beside `cases/` and keep the NVS count as the second line (chosen). A card written before
this change carries chain.json inside the case, so chain_load reads the old path when the new one
is absent - otherwise every existing case would report a rollback it never had - and the next write
puts it at the new path.

The other three parts, each a candidate pair:
- "Nothing recorded" is now HB_ERR_NO_RECORDS (-44) rather than HB_OK. Returning CHAIN_BROKEN would
  be a lie in the other direction: nothing is broken, there is nothing there. Keeping HB_OK with a
  sentence is the defect itself.
- The high-water count is raised at write time as well as in verify. Verify-only meant a case that
  was written and never verified had no count to compare against, and deleting the directory before
  anyone runs verify is the first move a rollback makes.
- `hb_evidence_case_begin` now forgets the cached chain. It did not, so after a case change the
  next verify answered with the previous case's count. It is also what lets the suite model a
  reboot, which is the only way the deleted-directory case can be reproduced in one process.

The host config stub was returning the default for every key and dropping every write, so the
rollback comparison had never run on the host - the same shape as Q197. It keeps a 24-slot table
now: the storage is the input, the comparison is the logic, and a stub that cannot remember
anything cannot exercise a comparison.

Verdicts after the fix, from host/tests/test_evidence.c, real writer and chain against a card in
/tmp: two records, case directory deleted, case re-opened -> -26 CHAIN_BROKEN "the chain covers 2
records but the index is missing"; chain state deleted too -> -42 CHAIN_ROLLBACK "no chain state on
the card, but this device recorded 2 record(s) for this case before"; a case that never held a
record -> -44 NO_RECORDS. Proven able to fail: against the pre-fix writer two of those three checks
fail. The deleted-directory check passes on the old code only because the old code cached the chain
across the deletion, which is exactly why the auditor had to reboot to see it.

## The record gets three rows, and the bar is what gives way

Mission Center has shown one row of the record on every panel, in every frame, for as long as the body
has been sized from a leftover. The chain, measured with HB_DUMP_TREE and a temporary probe (both
removed; the dump stays as a harness instrument):

- The action bar measured **79 px on the cardputer, 85 on the t-deck, 173 on the 170x320 boards**. It was
  `LV_SIZE_CONTENT` with `LV_FLEX_FLOW_ROW_WRAP`, so four text buttons stacked: the largest element on the
  page, and taller than the panel itself on two boards.
- The body is `region - bar - gap - chrome`, so the bar left at most one row, and `hb_app_body_for`'s
  clamp returned 22. The budget said content 96/139/177, which is why the number looked plausible: it was
  the region, not the room a row could reach.
- Measured capacity, `hb_app_body_for` itself: no bar 60/105/120/120 (cardputer, t-deck, t-embed,
  t-display-s3); with a one-line 26 px bar 30/60/75/75. Row 22, line 15.

**Decisions, in the order they have to be built:**

1. **Icons first.** Forcing the bar to one line with text moved the overflow from height to width: four
   labels do not fit 170 px, and with wrap off they hang off the edge (`'OPEN' box 131,284-172,299 in a
   170x320 frame`, 26 red frames). A bar of words cannot be one line at 170 px, so the icon strip is a
   prerequisite for the one-line bar, not a step after it.
2. **An icon is not allowed to be a guess.** Every icon on the bar must be identifiable without leaving
   the page: a focus label, a long press that prints the action's name, or the key binding printing it.
   If an action's icon cannot be made unmistakable, that action goes behind the key instead.
3. **The bar is one line everywhere**, icons on the smallest panels, abbreviated text where there is room.
4. **Row-based sizing.** The body is rounded to whole rows of 22, not whole lines of 15: on the smallest
   panel that rounding cost exactly the row between 60 and 66, and it would cost one again whenever a
   label's height changed.
5. **The floor is three whole rows, and it is loud.** The record never shrinks to fit the actions. Per
   panel, in order: normal chrome and gap; if the floor does not fit, compact (no section header, no gap,
   chrome zero); if it still does not fit, the actions go behind a key press and the record takes the
   region. The underflow names what it wanted and what it had - "wanted 66, had 32" - and fails at render
   time rather than clamping.
6. **Per-panel outcome with a one-line bar:** t-embed and t-embed-cc1101 reach the floor at step 1 (75 =
   three rows). The cardputer reaches it at step 2 (compact 69, row-rounded 66). The t-deck is the board
   that needs step 3: step 1 gives 60 and step 2 gives 44, and only the bar behind the key gives 77, which
   rounds to 66. The t-deck and the cardputer both have keyboards, so both can carry it.

**Rejected: hiding the actions.** Keeping the record whole by leaving the bar off the page loses the arm
state, and an operator who cannot see whether the thing is armed will guess. The record wins over the
bar's height, never over the bar's existence.

**Follow-up, after the layout change:** `hb_app_region_h()` returns `hb_ui_app_region()` (the region as it
stands, with the activity strip holding its lines) while `hb_app_body_for()` sizes from
`hb_ui_app_region_max()` (the region after the strip yields). Both are right and the names hide it: an app
that asks for "the region" gets a number that changes under it as soon as it asks for body space. Rename
them `region_now` and `region_after_yield` and have every view take both from the body function.

## The body is the sum of its rows, and there is no vertical slack

The mission page's body height is the sum of the rows it holds, with a 1 px rule under each row doing the
separating and no inter-row gap. That is a decision, not a tuning value: a 2 px gap made three rows need
70 px in a 66 px body, so the fit cut the row the arithmetic had just granted, and the gap was then being
chosen to make a sum close rather than to make the page read.

Measured on the four panels after the change (rows of record visible / actions / bar lines): cardputer
3 / 4 / 1, t-deck 2 / 4 / 1, t-embed 3 / 4 / 1, t-display-s3 3 / 4 / 1.

Two consequences worth recording with it:
- A row is one line (22 px) wherever its name and value can be shortened without changing what they say.
  The cardputer already ellipsised; the 170 px panels stacked, which made rows 36 and 52 px and spent the
  record's whole height on two of them. Making that uniform in hb_app_row itself fails six frames on other
  pages (app-nfc 'press poll' visible 8 px is not whole 15 px lines), so it is per page until those pages'
  rows are reviewed.
- A value whose truncation would invert its meaning keeps two lines and the body fit reports the shortfall
  out loud. No row on this page is in that class today.

## Symbols below 240 px, no hint strip, and a confirmation on the destructive action

The bar carries symbols on the panels narrower than 240 px, and the risk of a symbol-only bar is a wrong
tap on the one action that cannot be undone. The cheap answer is a hint strip under the bar explaining the
four glyphs. The arithmetic says no: a 15 px footer takes the t-embed's body from 88 to 73 px, which at
22 px a row is three rows becoming two, so the hint costs exactly the row it was written to explain, on the
two panels that had just gained one.

So the hint is not bought, and the protection goes where the risk actually is. END is the only irreversible
action on the page - it closes the case - and it now asks first: the bar swaps to CONFIRM END and CANCEL,
in the same one line, at the same height, with the record keeping every row it had. The other three actions
stay unlabelled and are learned in a session; none of them destroys anything.

Recorded because it is a trade, not an omission: the four symbols are not explained anywhere on the device,
and the page pays for that with a confirmation step rather than with a row.

## The value takes the width it needs, and the label keeps the rest

hb_app_row's one-line branch floored the value at half the row and gave the label what was left minus 8.
On a 130 px row that is 57 px for the label whatever the value needed, so "Humidity" (68 px) was drawn
"Humi..." beside "46.0 %", and "Beacons plus" was cut on a row where the pair fitted with room to spare.
The floor exists for a real reason - the CSI row is built with "stopped" and then says "no frames: nothing
heard", and a content-sized value grows to 185 px inside a 130 px row - and that reason is served by
bounding the value, not by giving it half the row.

Three variants were measured with the sweep after each: every row one line globally (six frames fail),
the floor at one short token of 24 px (shortened labels 21 to 5, none of them labels, 215 frames green),
and the per-page label shortening alone (21 to 17, green). The floor at 24 px and the shortened names are
both kept, because they answer different failures: with the floor gone "Out of scope blocked" draws in
full but wraps to two lines on the 170 px boards and the record drops from four rows back to two.

The consequence is the one that matters: with the floor at a token, no legitimate label is shortened
anywhere in the tree, so the render can refuse a shortened label instead of reporting it. It does.

## The band says two counters, and the form it draws is the one that fits its own box

"OBSERVED NONE  CONFIRM NONE  BUILT" was three facts joined by spaces, and on a 240 px panel it drew as
"OBSERVED NONE / CONFIR..." - a count, a separator and a stop, with the second counter never said. Two
changes, because there were two faults: the line carried a third fact that is not a per-case count at all
(the build decision is what the verdict chip above carries), and the form it drew was chosen from a width
the budget assumed rather than from the box the label actually has.

The band now reads "OBSERVED <evidence> / CONFIRM <confirm>", folded to "OBS <e> / CF <c>" when the full
words do not fit, and the choice is made by measuring the label that will draw it. The budget's width and
the label's width differed by the label's padding, which is how a one-line band came to be planned and a
dotted one drawn.

## The strip gives up the percentage first, then the brand, and the clock and the battery are last

The bar hid the battery percentage, the temperature, the storage tag and the battery icon before it would
hide the wordmark, so on every crowded panel it shed its own charge and kept its own name. That is the
wrong order for a device whose job is a timestamped record, and it was never chosen: the list was written
once, in the order the items happened to be created.

The order now, first given up to last kept: the battery's percentage (the icon still says what the number
was for), the brand - name then mark - the temperature, the storage tag, the build, both radio glyphs, the
owner's mark (word, then one letter, then gone), the battery, the clock. The percentage is not a whole
item: it is the battery's own first reduction, which is why it can go before the brand and the battery can
still be the last thing standing beside the clock.

Two consequences worth naming. On the 170 px boards the radio owner's mark does not survive: with the SIM
tag in the strip (a host-harness fact, absent on a device) the owner's letter plus the clock plus the
battery need 134 px of a 132 px budget, and the order says the battery outlives the owner. On the 240 and
320 px boards the wordmark is what pays for the owner's mark while a scan runs, for the same reason and by
the same arithmetic: the fit spends the budget from the least useful fact down.

The fit also runs again after every refresh, not once at build: a temperature that arrives later used to
push the bar back over its width in silence.

## The owner's mark names the radio mode, and the radio layer learned that BLE is a mode

The mark was written from a prefix test on the owner string, "ble" for BLE and "wifi" for everything else.
The owners are "ble-lab", "nfc-lab", "wifi-lab", "csi" and "defense", so the BLE lab, the NFC lab and
Defense all made the strip say "wifi" - an indicator that exists to stop a screen implying the wrong radio,
stating the wrong one.

It now names hb_hal_radio_mode(), the enum the radio layer already arbitrates on, so the mark cannot
disagree with the layer that granted the radio. That exposed a gap the string test had been hiding: BLE was
not a mode at all, and its only caller asked for HB_RADIO_SCAN, the same mode the Wi-Fi lab asks for, so the
layer could not tell the two apart either. HB_RADIO_BLE is a mode now, appended so no existing value moves,
and the BLE lab acquires it.

## Two clusters in one bar: the fit reserves the gap, and the placement refuses an overlap

The owner's mark was drawn 2 px inside the SIM chip on the 170 px boards. Nothing compared where the right
cluster ends with where the left one ends: the fit measured the two clusters' widths against the panel and
called a bar that fitted by zero a fit, and the placement pass placed items without ever asking what was to
their left.

The fit now reserves the strip's own item gap between the clusters (a number taken from the style, not
typed beside it), and the placement pass compares the leftmost item it placed with the left cluster's right
edge plus that gap and refuses the frame when they cross. The refusal is wired into the renderer next to the
row-label and action-bar refusals, so a frame that overlaps is not written.

The check fired four times before it passed, and it was right to: it was reading coordinates the layout had
not yet taken, so items that had moved reported the boxes they held before they moved. The boxes are read
back after the layout now. A gate that cannot fail would have called all four frames green.

The sweep also counts a refused frame as a failure now. It did not: the expected count was the frames on
disk, so four refused frames read as "211 frames, 0 failed" - the same family of defect as a checker that
reports on something other than what the run claims.

## The counters row is a line the panel reserves, not a line it hopes for

Where the band is dropped (the cardputer) the panel leads with the page's title and the counters row in
values-only form, and the body sits below both. The card is content-sized and its children are aligned, so
two labels left to the layout both land at its top-left corner and draw through each other; and
`hb_app_body_h` reserved one line box for "the title" whatever the panel led with.

Candidates: (a) give `hb_card` a flex column so its children stack - rejected, every panel in the tree
aligns its body by hand and a flow would move all of them; (b) place the two labels and have the body
reserve the sum of the leading labels' own line boxes - chosen. One pass over the panel's leading labels,
each one's own font's line height, which is the same number the placement offsets by. A panel that leads
with one label reserves exactly what it did before.

## A compact panel still pays for the lines it leads with

The compact path in `hb_app_body_for()` was `region - bar_h`: it dropped the section header, the gap and
the card's padding, and then also forgot the one line the panel still led with. On the cardputer that made
every compact app page ask for three rows of body in a region that holds one and a half, and the rows past
the fold were drawn over the activity strip. Adding the page's title and the counters row made it visible
because it added a second leading line, not because it created the fault.

Chosen: subtract the leading lines - the page title at the small line box and, where the band was dropped,
the counters row at the extra-small one - in the compact sum as well as the normal one. The cost is real
and it is stated: the cardputer mission page now shows one whole row (Bound), where the frame before this
change showed two whole rows and a third cut to the tops of its glyphs.

Rejected: leaving compact alone and treating the strip's give-back as the payer - the give-back is 13 px
against 35 px of leading lines, so it cannot pay for them.

## On the cardputer the counters cost one of the three rows, and that is the price

Stated in the owner's words: the counters now cost one of the three rows, so the cardputer shows Record,
Bound, Expiry and Out of scope is one scroll below. That is the price of the counters being visible at all,
and it is worth stating rather than calling it a wash.

The alternative was a page title and a counters row pinned above the record, which left one row under them;
a one-line title-plus-counters saves 17 of the 35 px and buys back nothing, which is the worst of both -
the chrome is still paid for and the row still does not arrive. The counters belong in the record, where
they scroll with it.

The row's label is "Record", not "Radio": "Radio  NONE / NONE" reads as a statement about the radio - that
there is no radio - when it counts what has been observed and confirmed.

## The temperature slot is deleted, not hidden

Written from the system state and moved to just before the battery in the shed order - so it could only
lose to the battery and the clock - the temperature drew on none of the five boards: the cardputer and the
three 170 px boards have room for the clock and the icons, and on t-deck the version chip takes the last of
it. A slot that draws nowhere is dead UI however live its refresh is, and a shed step that never fires is a
budget line that lies. The reading stays in the system state, and the monitor app shows it in detail, where
there is room to say what it is.

## The fit sheds until the placement says it clears, not until a sum of widths says it should

The sum left out what the placement does - the gaps it draws, the items it skips, the boxes it reads back
after the layout has taken them - so a bar that fitted by zero was 2 to 4 px over once placed, and the
overlap was refused after the fact by a log line instead of being fixed by one more shed. The fit now runs
the placement itself and sheds one step at a time until the placed boxes clear; the complaint moved into
the reporting pass, so the fit working is no longer reported as the fit failing.

## The wordmark draws on no board, and the fixture tag is not why

Measured with the tag suppressed (HB_STRIP_NO_SIM=1), the left cluster - mark, wordmark and version chip -
is 139 px and the right cluster - clock, percentage, storage tag and the three glyphs - is 213 px. The
widest board is t-deck at 320 px, which leaves 292 px after the strip's padding: 352 px of items against
292 px of bar, so the fit sheds the percentage (30 px), still cannot fit, and the wordmark is the second
thing to go. On the 170 px boards the shortfall is 220 px. The tag's 46 px was never the cause; the icons
and the clock are 213 px on their own.

So the wordmark cannot draw on any of the five boards as the bar stands, and the choice is what loses to it:
the version chip and one glyph would free about 64 px, which is not enough on t-deck (352 - 292 = 60 px) and
nowhere near enough at 170 px. Keeping the fixture tag out of the frame is still right - it is what a device
shows - but the wordmark needs a decision about what else leaves the bar, not a knob.

## A compact panel spends nothing on itself, and the rule lives where every panel passes

Q264 closed named fourteen frames whose body ended below the content region. The arithmetic that sizes a body,
`hb_app_body_for()`, already subtracted the bar, the gap above it and the panel's chrome - and then said, in
compact, that the panel "leads with nothing but its own section title" and gives the body the region less the
bar. Only the mission page honoured that. Eleven other views asked for a compact body and drew a title in the
room the body was given: on the cardputer, defense-center built a 67 px panel around a 44 px body in a region
whose content ended at 105, and the body's bottom was 136. The rule was written in one view and remembered by
none of the others, so it moved to `hb_app_panel()`, where every panel passes: a compact page drops the
title.

The terminal's fault was a different one. Six command buttons at page size wrapped to two rows of 103 px on a
240 px bar, taller than the whole content region (region_max 95), and the output below them got 22 px. The
commands are `hb_button_sm` now - the variant the mission page's own bar already used - so the bar is 42 px on
the cardputer and 62 px on the 170 px boards instead of 103, and the output keeps the rest. It still wraps:
seven buttons cannot sit in one row at 240 px (six take 211 px and the seventh needs 30 against 22 free) and
cannot at 170 px at all, so "one row" would be a claim no board can keep. What the fix guarantees is that the
bar is measured and the body gets what is left. The view still builds the bar first and measures it before it
asks for the body, which is what makes a wrapped bar honest rather than a guess.

## The reconciliation that was built and dropped

Before the title rule, a fit ran in the give-back loop: after `snap_workspace()` settled the content the page
really had, `hb_app_panel_fit()` re-sized every panel to that number, whole rows only. It was built,
measured, and removed, for two reasons that the measurement made plain. With the title rule in place no frame
needs it - with the fit disabled the sweep is still 220 of 220 - and with the title rule off it cannot rescue
the frames that fail, because a panel whose chrome alone overflows has no room to give a body and the fit
correctly declines to cut a body below one whole line. A guard that no frame needs and that cannot catch the
frame that does is dead code, so it went, along with the two object flags it used. What is left is the plan
being right when it is made, which is the cheaper place to be right.

## The body-fits check is the gate, and it cannot pass on a budget of zeros

The check that measures a page body's bottom against the content region's bottom was behind `HB_BODY_FITS=1`.
It is the gate now: `HB_BODY_FITS=0` exists only to prove the fix in the other direction. It compares against
status plus header plus content - the region starts below the status bar and the page's header band, and
comparing against status plus content alone named every frame on a board with a header as an overrun. It also
refuses a content region of zero rather than passing: `hb_ui_budget()` reports zeros and logs when it is read
before the budget is applied, and a check that compared a body's bottom against zero would be a check with
nothing to say.

Measured both directions on the final tree, same build, one fix disabled at a time:

- title rule off: cardputer 03-defense-center body 136 vs region 105, 06-terminal 144 vs 109, 10-csi-motion
  136 vs 105; t-embed 06-terminal 327 vs 320. Both boards exit 1.
- terminal bar back to page-sized buttons: cardputer 06-terminal 162 vs 132; t-embed 351 vs 306. Both exit 1.
- both on: 220 frames, 0 failed; five boards exit 0 on the gate.

## The shed order gives up the bluetooth glyph before the wifi glyph, and the order is asserted where it can be reached

The order shed wifi before ble, so a bar short by one glyph kept the paired link and hid the radio the device
does its work on - the least consequential of the two survived. The two steps are swapped: ble goes first,
wifi is the last glyph standing.

The order was also untested, and untestable by any frame: on the cardputer the fit stops after the storage
tag, and on t-deck after the percentage, so no board's bar is narrow enough to reach the glyph steps at all.
Two harness pieces make it reachable, both host-only: `hb_hal_strip_reserve_px()` takes pixels away from the
strip's right cluster (zero on a device), and `HB_STRIP_ORDER_CHECK=1` walks that reserve from 0 to 160 px in
4 px steps, re-running the fit and asserting the one property the order exists to keep - the bluetooth glyph
never survives while the wifi glyph is gone. `sweep.sh` runs it per board, before the frames are cleaned.

Measured both directions through the sweep, same build, order swapped back:
- wifi first: "FAIL cardputer: the shed order keeps ble and drops wifi" and the same for t-deck; sweep 220
  frames, 2 failed.
- ble first: sweep 220 frames, 0 failed; tests 17 of 17; codes 35 distinct; callers 474 non-static, 77 on the
  baseline, none new.

The three 170 px boards pass the property with nothing to spare - their bar hides both glyphs before the
reserve reaches the step where one survives - so the check bites on the two wide boards and is vacuous on the
narrow ones. That is the honest shape of it: two boards can fail it, and both did.

## The strip may only draw a value the device can defend

Q268: hb_sys_time_str() formatted the platform RTC with no state check, and the status strip called it
unconditionally. On a device that has not reached SNTP the RTC is the epoch, so the strip drew 02:00 under
Cairo - a plausible time, fifty-six years wrong, on the device whose purpose is a timestamped record.
hb_time.c was honest and the settings page was honest ("--", "monotonic-only"); the strip was the one surface
that asked for a number it could not have.

The rule, and it is about every surface: the strip may only draw a value the device can defend. Not a value
that looks right. The guard lives in hb_sys_time_str() - "--:--" until hb_time_clock() == HB_CLOCK_SNTP - and
not at the call sites, because three of the four callers already checked the state and the fourth was the
strip: a guard per call site keeps that failure available. "--:--" is the same five characters as "00:00", so
the box does not move when a real time appears, and it draws in the dim colour the other dead items use. The
settings row stopped answering "--" for itself and asks the same function.

The proof had to move off the frame to be a proof at all. hb_sys.c and hb_time.c were excluded from the host
build and the harness replaced hb_sys_time_str() with the literal "14:07", so a frame would have kept drawing
"14:07" beside "--" whatever the fix did - a proof that cannot fail. Q280 made both files compile on the host
(two shim headers, one stub unit, the duplicate stub deleted; srclist 48/78/31 where it was 46/78/33), and
test_clock now asserts the rule: an undisciplined clock draws no time, a synced clock draws the pinned time,
and the strip and the settings row read the same string. With the guard disabled the first and third fail
(5 passed, 2 failed, the same two the auditor measured on 2a2ba90); with it in, 7 of 7 pass.

Two labels move on 07-settings, and both are intended. The uptime is a measurement through the HAL now
instead of a declared 4210 s, so it reads the run's own age (79 s on the run that wrote this). The board
string names the render: "ESP32-S3 (host render)". Neither is drift; a frame diff that shows them is showing
the harness stopping the pretence that it was the device.

## Q262: where a page says that it did not fit

Four conditions were prints: the record shorter than three rows, the action bar wider than its row, a row label
cut in its cell, and the row-source table full. Three were compiled out of the device image and the fourth was a
log line, so on the glass nobody could learn that a page had lost something. They are one note now, and the
question this entry answers is where the note is drawn.

Candidates, measured on the rendered frames rather than argued:

1. A second chip beside the claim in the header band. On 320x240 the row holds the back arrow, the title and the
   claim in 293 px of 292 - it is already one pixel over - and the full note needs 138 px. On the two 170 px
   panels the row is full with the claim and the axes. A chip that does not fit is a fact that leaves the screen
   silently, which is the defect this state exists to end, so the chip is measured before it is shown and gives
   way in three steps: the full note, the short note ("CUT 22PX"), then the one word ("CUT"), with the title
   giving up the width it needs, cut at a word boundary and never with a dot - an ellipsis promises more text and
   the note beside it already says what the rest of the row is. One wording everywhere: "CUT 22PX", "BAR 9PX",
   "LBL <name>", "SRC <name>", and the first word alone only where a row cannot hold the whole of it. The frames
   show the cost: at 320x240 the app name is "Wi-Fi" where it was "Wi-Fi Lab"; at 170 px the chip is the one word
   "CUT".
2. The state slot of the app box on a panel with no header band (the 240x135 cardputer, where the band does not
   exist at all). Chosen, because it is the only surface that panel has: it is the line the claim is drawn on.
   The note takes the line whole while it shows and the axes comes back when it clears. Sharing the line was the
   first attempt and it read "OBS NONE / CF N..RECORD 22PX CUT": two unreadable halves where the panel could hold
   one readable fact, and the rarer state wins - the note fires on none of the 220 frames, the axes on every one.
3. The status strip. Rejected: the strip sheds by its own order (Q265 closed) and the note would be dropped exactly
   when the strip is tight, which is the cardputer; it is also page state on a surface that shows device state.
4. A row at the top of the record. Rejected: the note would cost the row it exists to report.

The note fires only when something was actually lost, not when a page is merely below the design's three-row
target: the cardputer is 6 px short of three rows on every app page and 14 px with two buttons, and a warning
that is on every page is a warning nobody reads. For the body that means a body that could not hold the rows it
was given, and the number in the note is the px the record exceeds the body.

No page in the tree over-fills today: 0 of the 220 swept frames carry a note. The state is therefore a guard
against the next page that does, and the two frames attached to the commit are harness fixtures
(HB_FIT_FORCE / HB_FIT_FORCE_SHORT) that prove the state draws and fits; they say nothing about how often a
person would see it.

Known gap at the time, now closed by Q286 closed below: on the 240x135 cardputer the thirteen apps that build with
hb_app_panel have no header band and no box, so their pages had no surface for the note (budget on that panel:
status 32, header 0, actions 0, activity 0, content 103 - the strip and the body are the whole screen). The two
box apps showed it and the rest did not. Q286 closed moved the note to the strip, which every page carries.

## Q286 closed: the note draws where the fixture tag draws, and the record has to agree

The state this commit fixes: the condition fired on the cardputer (266 px cut on app-mission) and nothing reached
the frame, because the sink was bound by a surface that exists on some pages only - the header band, and the app
box where there is no band. A page with neither kept the band sink, which is bound and draws nothing on a panel
with no band, so the sink reported itself bound while the frame carried nothing. Of the 17 cardputer app frames,
3 drew the note and 14 did not. The frames that showed it were made by setting HB_FIT_FORCE by hand, which is not
a fixture: nothing in the tree set it.

Candidates:

- F1, bind the box sink from every page. Rejected: it makes the class of page that has no box silent by
  construction, which is the defect, and it leaves the state drawn on a surface that is only sometimes there.
- F2, draw it in the status strip, where the SIM tag is - the one surface every page carries on every board.
  Taken. One sink, one owner, and a page cannot forget to bind it because the strip is built before the page.
- F3, put the note in the frame record and fail the layout check when a note exists and no text draws it.
  Taken with F2: without it the state is unobservable in the record, and a state nobody can observe in the frame
  record is a state that does not exist.

What F2 costs, measured rather than assumed:

- On 240x135 and 320x240 the full note draws in the strip's left cluster after the SIM tag, and the clock moves
  right and stays: cardputer "CUT 266PX" at 71-135 with 14:07 at 187-225; t-deck "CUT 229PX" at 71-135 with
  14:07 at 165-203.
- On a 170 px panel a nine character note takes the clock's whole slot. The bar's own order says the clock and the
  battery are the last two standing, so the note gives up its number before the bar gives up the time: t-embed
  draws "CUT" at 71-110 with 14:07 at 117-155. The word stays because a mark that something did not fit is worth
  more than a blank where it happened; the number comes back if the short form does not buy the clock either.
- The title no longer gives up width for the note on the panels that have a band: "Mission Center" is whole on
  t-deck, and the axes line is whole on both banded panels.

Still missing on the banded-less panel, and named in the prints gate rather than left in prose: the strip has room
for the word and the number and nothing says what the number is about, because those thirteen pages have no claim
surface at all. That is the same panel budget, and it is the user's decision.

## Q274 closed: a rotation that cannot keep the history must not cost the cap

The file's cap is the promise it exists to keep (Q124 closed); one generation of history is a convenience. The rotation
closed the handle, called rename() without looking at what it answered, and zeroed the byte count, so when the
rename failed the next write reopened in append mode onto a full file and the cap was gone: 422793 bytes against
262144, and the rotation retried on every line from then on. On the volume this device uses a rename onto an
existing name fails outright, so the second rotation onward never happened at all - the first rotation worked and
the file then grew without a ceiling.

Candidates:

- Truncate when the rename fails. Keeps the cap, gives up the history in exactly the case where it cannot be
  moved aside. Taken as the fallback.
- Remove the previous generation, then rename. This is what makes the rename legal on a filesystem that refuses
  to replace, so the ordinary path keeps its history. Taken as the first attempt.
- Stop persisting when the rotation fails. Rejected: a silent log is the defect this whole series is about, and
  the ring would have nothing to say about why.

The ring gets one line when the history is dropped, so a rotation that did not happen is not a rotation that
quietly did not happen. The suite asserts both halves in the same commit as the fix: the file stays under the cap
(422793 before, 160590 after) and the log keeps writing (1515 -> 1516 lines), because a fix that stops writing
passes the first half and fails the second.

## Q286 closed follow-up: the note fires only on what cannot be reached (Q290, Q291)

The condition was wider than its wording. `fit < vis && total > limit` means "this body holds fewer children than
it has", which on a 135 px panel is a page that scrolls - the row is reachable and nothing was lost. Measured, it
put "CUT" on 9 of 17 cardputer app pages and 8 of 17 on t-deck, and the word was false for eight of those nine:
files 48, ir 82, logs 143, mission 266, monitor 140, nfc 75, settings 22, subghz 74 were scrolls, not cuts. A
warning on half the pages is the warning nobody reads that the same file argues against.

What the note fires on now, and only this:

- a bar whose buttons do not fit (`BAR nPX`) - the actions are not reachable,
- a row whose source could not be recorded (`SRC name`) - the provenance is gone,
- a label cut inside its own cell (`LBL name`) - the text is gone, not scrolled to.

The scroll is a number the record carries (`"scroll"`) and the sweep prints per page and per board, so it stays
visible and can be reduced without being drawn on the glass. On the cardputer that line reads: mission 266, csi
176, logs 143, monitor 140, ir 82, nfc 75, subhq 74, files 48, settings 22.

The consequence, measured before the change and after it: no page in the tree fires the note now. Across 85 app
frames on five boards every note was a scroll - 44 of them - and zero BAR, zero SRC, zero label. The state is a
guard with a fixture, which is honest only while the fixture is one the tree makes and the record carries it. Both
are true: sweep.sh renders app wifi with HB_FIT_FORCE and T8 holds the record to the glass.

Q290, T8's allowance. It accepted any drawn text of three characters or more that was a prefix of the note, so a
record claiming "CUT 1234567PX AND A LONG SUBJECT +1" passed against a strip drawing "CUT". The record now carries
two fields - `note`, the state the page built, and `note_drawn`, the form the strip actually drew - and T8 fails
when either is absent, when the drawn form is neither the note nor a whole word of it, and when no untruncated
text in the frame equals it exactly. The rect's own truncation flag is read rather than assumed.

Q291, the fixture. It was forced on app mission, which carried a note on every board without the knob, so the
frame proved nothing about the forcing path. It is forced on app wifi, which carries none (scroll 0, no bar, no
label cut, no lost source), so the forced note is the only note on the frame. The shed order is measured on a
frame that carries a note for the same reason.

The one trade the narrow panel still forces, measured: on 170 px the SIM tag, a three character note and the clock
do not fit together - "BAR" costs the clock by 4 px. The clock is the last thing the bar gives up, so the note
takes the SIM tag's place while it shows: t-embed draws "BAR" and 14:07 with no SIM tag, and the tag comes back
when the note clears. On 240 and 320 px all three fit and the tag stays.

## Q286 closed follow-up: the fixture fact moves off the picture

The SIM tag is the frame's only mark that it is a harness frame, and on a 170 px panel the note displaces it -
so a picture could drop the fact that it is a picture. On a real board the tag does not exist at all (there is no
simulated HAL), so the conflict is a conflict between two pictures, not between two facts. The record carries it
now: "fixture" says the frame is a harness frame, "fixture_tag" says whether the tag is on the glass, and T9 fails
when the field and the glass disagree in either direction - a tag reported shown inside a hidden strip is the same
defect as a sink that reports itself bound while drawing nothing.

## Q276: CLEAR means the card, and the page says what the card holds

The button emptied the ring and left the file, so the page said cleared while every line was still on the card and
the next line was appended to them: the label meant "clear the view" and read as "clear the record". The probe's
section D had printed the number for hours - "before clear: 10 lines; ring count 0; file after clear: 10 lines" -
and nothing asserted it.

Two things, because the second is why the first went unnoticed. CLEAR now truncates the file and zeroes the byte
and line counters. And the page shows them: "card: 0 B, 0 lines", counted as lines are written rather than by
re-reading a 256 KB file on every refresh, seeded from the file when the handle opens. The status lines moved to
the top of the body: they were appended after nine log rows, and on a 135 px panel the body shows four, so the two
lines that say whether the card is being written and what it holds were the two nobody could reach.

The suite asserts both halves in the same commit: the file after the clear (10 lines before the fix, 0 after) and
the counters agreeing with it (0 B, 0 lines), because a page that reports a size nothing measured is Q275's shape
one layer up.

## Q292: the field the checker read was not on the array it read

T8's fourth clause read `t.get("tr")` on entries from collect_texts, and collect_texts wrote no "tr": the lookup
returned None, `not None` is True, and the "untruncated" half of the check passed for any matching string. The flag
existed on the rect array - main_render writes "tr" for the labels the toolkit measured - but the strip's note is in
no rect, so the array with the flag did not hold the widget and the array that held it had no flag. The comment said
the rect's own truncation flag was read; it was not, which is the third instance tonight of a field that reports a
fact it did not measure.

The flag is written where the label is in hand, in collect_texts, and the checker stays a reader. It is
"long mode truncates and the text needs more than the box gives it", with a one pixel tolerance: a chip's box is
measurably narrower than its own text by that much, and that is rounding rather than a cut. Proved on all five
boards - the fixture note reports tr 0 everywhere - and the clause proved able to fail by setting tr 1 on the drawn
note in a record, which turns T8 red. Truncated texts do occur naturally in the tree (the intro scenes carry them),
so the field is not a constant zero either.

## Q296 and Q297: the counters read a file they could not read, and zeroed one they did not clear

Q296: the handle was opened "a", which is write-only, and the seeding below it read the file to count its lines -
fgetc failed at once, ferror was set, and s_file_lines seeded to 0. The byte seed worked because fseek/ftell need no
read, so the pair looked plausible and the line half was wrong on every open over a non-empty file: a device booting
with yesterday's log reported its bytes and one line. "a+" reads. The cost is named rather than denied: the seed now
reads up to the file's own 256 KB cap inside s_lock on the first write after an open, and that is unmeasured on a
device.

Q297: CLEAR's failure branch closed the handle, opened "w", closed it, and zeroed both counters regardless - so on a
card that refused the write the file kept every line and the page said cleared. Measured read-only: 10 lines before,
10 after, page said 0 B, 0 lines. The counters are only zeroed when the file was actually emptied, and the ring gets
one line - only when there was something to clear, because a frame that logs a refusal to empty an empty file is a
frame that produces a log line for nothing, and the harness fails those by design.

Two sections join the suite with the fixes: D3 (ten lines, a re-init, one more: the page must say eleven, and with
"a" it said one) and D2 (a read-only card: the page must still report the file's lines and bytes). One commit rather
than two, because the probe file carries both sections and splitting it would have meant a commit whose suite does
not build.

## Q294 and Q295: a fact with no reader, and a tag read from outside the view

Q294: "fixture" was required by T9 and its value was never read, which is the shape of a field that rots. The sweep
reads it now, on the two frames it can: the natural app wifi frame must say fixture true with the tag shown, and the
forced fixture frame must say fixture true whether the tag is displaced or not.

Q295: T9's glass side read the texts alone, so a SIM label clipped out of view (v 0) made the check fire on a frame
that does not show it. It reads v with the text now. The alternative - weakening the record's side back to the chip's
own flag - would undo the ancestor read that the sweep taught us to make.

## Q300: the sweep's expectation comes from a declaration, not from its own run

The sweep printed "225 frames, 0 failed" and never compared the number to anything, so deleting the 06-terminal
scene left "220 frames, 0 failed" and exit 0: five frames gone, one per board, green. The renderer's exit status
covers a frame that was refused; it cannot see a frame that was never asked for.

Two halves, because either alone leaves a hole. The renderer gains a `scenes` list mode beside the `apps` one it
already had, and the sweep requires every declared scene's frame and every app's frame by name - so a scene that
stops writing while staying declared fails. And the sweep carries the list of scenes the product must render, which
is compared against the table: deleting a scene is then a deliberate act that shows in the same diff rather than a
frame that quietly stopped existing. Not a pinned count - that is a number to bump until the line is green - and not
a comparison to the last run, which ratifies the shrink the second time.

## Q301: CLEAR leaves neither generation behind

CLEAR truncated system.log and left system.log.1 - the rotated generation, at the full 262 KB cap - while the page
said 0 B, 0 lines. That is Q276 one file over, and worse in one way: the number that would have shown the remainder
is the one Q276 added, so the page looked more trustworthy than before. Any device that has rotated once reaches it,
and clearing before handing the card over is the case the button exists for.

Both generations go, in the same lock, and the counters are only zeroed when both are gone; if the generation
cannot be removed the page keeps reporting and the ring says why, the way Q297's truncation does. The suite's D4
asserts both: after a real rotation, CLEAR leaves system.log 0 and system.log.1 absent (262226 bytes before the fix).

## Q304: the branch that could say two false things at once

CLEAR truncated system.log and only then asked whether the rotated generation could be removed. If that remove
failed, the counters were kept - describing bytes that were already gone - and the ring said the card refused to
clear because "the log's file still holds its lines", naming the one file that was empty. The page corrected itself
on the next line, because the handle was NULL and the reopen reseeds from the empty file, so the durable wrong
statement was the ring line: an operator reads it, opens system.log, finds nothing, and stops believing the log.

F2 taken: when the truncate succeeded the counters go to zero, and the line names the surviving generation. F1
(remove first, then truncate) throws the history away to reach the same honesty; F3 (both generations on the page)
widens the page for a branch most units never reach.

The branch is made to fire on the host rather than asserted from reading it: a non-empty directory in the rotated
file's place makes remove() fail while the same directory accepts the truncate of the other file. Before: page says
699 B, 40 lines over an empty file, ring names the empty file. After: page says 0 B, 0 lines, ring says the rotated
generation could not be removed and still holds its lines. Whether a real card can refuse the remove while accepting
the truncate is not established - Q274 closed recorded this volume refusing a rename onto an existing name, which is the
same class - so the branch is exercised, and the volume remains unmeasured.

## Q279: what a card would have to show, and why the host cannot show it

`hb_log_write()` takes `s_lock`, writes the line with `fprintf` and then calls `fflush` on it, and gives the lock
back - one flush per line, inside the mutex, for every line the firmware writes. The first write after an open also
seeds the counters by reading up to 256 KB inside the same lock, and the space check runs every 32 lines. The lock
is taken with a 20 ms timeout; a line that cannot take it is dropped and counted.

On the host that path is a file in a page cache: `fflush` returns when the bytes have been handed to the kernel, so
the probe measures the cost of `fprintf`, not the cost of the card. A real card answers a flush only after the flash
translation layer has programmed a page, and every so often after it has erased a block first - a stall of tens to
hundreds of milliseconds that no host run produces and that no amount of host instrumentation can invent. This is
why Q279 is a write-up and not a fix: the defect, if it is one, lives in the time a card takes, and the tree has no
card.

What a card would have to show before this closes, in the order the numbers would arrive:

1. **Per-line flush latency**, p50, p99 and max, over at least 10 000 lines written at the shipping rotation cap
   (256 KB per generation) on the card the product ships with, with the part number and the filesystem recorded
   beside the numbers. A distribution, not an average: the stall is the finding, and an average hides it.
2. **The worst single stall, against the 20 ms lock timeout.** Any line that could not take the lock is dropped and
   counted; the run must show `s_dropped` at 0, or the count and the page that shows it.
3. **The first write after an open**, measured on its own: it reads up to 256 KB inside the lock, so it is the
   longest hold the path has, and it happens exactly when a person opens the Logs page.
4. **A burst**: 1 000 lines as fast as the firmware can emit them, with how many were dropped, how many the ring
   still holds, and what the page says afterwards. The ring is 512 entries; a burst that loses lines is fine if the
   page says so and is not fine if it does not.
5. **A full card and a card that refuses the open**, with the page's own words: "no room" and "no file" (a closed finding), the
   counts, and the ring line naming the failure.
6. **What the screen does while the lock is held**: the UI thread blocks on the same mutex, so the question is
   whether a slow flush shows as a stutter on the glass. A frame rate measured across a burst answers it.

The decision this write-up leaves open, and it needs the numbers above before it can be made: whether the lock
should cover the flush at all. Holding it for the whole line keeps the durable copy and the ring in step and makes
every other writer wait for the card; dropping to a ring-only fast path for the UI thread would take the card's
latency off the screen and would let a crash lose the lines the card never saw. Both are defensible, and which one
is right depends on the stalls a card actually produces.

Status: unmeasured. No card has been run against this path, nothing here is a measurement, and there is no date.

## Q309 closed: the lock's set path was the bypass the recovery document denied

`docs/RECOVERY.md` said the console was the way back from a forgotten PIN "only if the PIN is known;
there is deliberately no bypass, because a bypass would make the lock decorative". Two commands later
the same document listed `lock set 1234`, and that command reached `hb_lock_set()`, which wrote a fresh
salt and hash over whatever was in NVS without checking anything. A person holding the device could
take it from the console in one line, and the sentence that said otherwise was two lines above the
instruction that did it.

The refusal is in `hb_lock_set()` and not in the console's branch: it returns `HB_ERR_STATE` when a PIN
is already set, so every caller passes it, and the only way to change a PIN is `lock clear <old pin>`
- which verifies at `hb_console.c:145` - then `lock set <new pin>`. The console's branch reads the
state after a failure only to print a sentence a person can act on; it does not decide anything.

Proved in both directions in `host/tests/test_lock_wiring.c`: a set over an existing PIN is refused and
the PIN that was there still verifies, while the PIN the refused set named does not open the lock; and
with the lock cleared, a set succeeds and the PIN it wrote is the one that verifies. Removing the guard
in a copy fails three checks there, including "the refused set did not replace the PIN" - which is the
bypass itself, reproduced.

The two documents were corrected to what the tree does. `docs/RECOVERY.md` now says a PIN is changed by
proving the old one, and that a forgotten PIN is cleared by `erase-flash` from a workstation: that is a
cable, not a bypass, and the lock claims nothing against a person who has one. `docs/FAILURE-CHECKLIST.md`
said "No lock is implemented" while `hb_lock.c`, `screen_lock.c` and the Settings row existed; it now
says what the lock covers - the glass, with the lock screen shown at boot when a PIN is set - and what
is still missing, which is a way to set a PIN from the UI at all: the SET PIN screen has no caller, so a
PIN is set from the console, and the lockout counter is in RAM, so a power cycle clears the wait.

## Q308 closed: three sentences said the device cannot verify a chain, and it can

`hb_claims.h` (C20), `docs/CLAIMS.md` (generated from it) and `docs/FEATURE-INVENTORY.md`
all said nothing on the device verifies a chain, citing `hb_chain_verify` having no
caller. The console starts at boot (`qareen.c:56`) and its `verify` command
(`hb_console.c:215`) calls `hb_evidence_verify()`, which loads the chain state, re-reads
every artifact the index names, re-hashes each one, checks the index against the records,
recomputes the chain head and compares it with the saved head, and returns a distinct
code for CHAIN SHORT, UNSIGNED, ROLLED BACK, NO RECORDS, NO COUNT, LEGACY STATE,
UNREADABLE STATE, UNLISTED ARTIFACTS and IMAGE HASH. A person can check a chain on
demand, from the console, in recovery as well as in the normal command set.

The three now say what is true: verification exists on demand from the console, and it
runs at neither the write path nor when a case is opened, which is why C20's axes stay
NONE. No behaviour changed in this commit: the case-open call site is queue item 5.

`docs/CURATION.md:27` still carries the same sentence against tree `0731acd`; it is a
stale document rather than a live claim, and it is on the dropped-work list with the
commit where it stopped being true.

## Q310: a field named for a thing it did not record

`hb_gate.c:129` set `.pin_set = hb_lock_is_set()`, and the sentence above it said the field records
whether authentication stood in front of the device. It records that a PIN value exists. A device can
hold a PIN and still have let a write through without asking for it, so the record could claim an
authentication that never happened, in the same JSON as the `decision` field that says what the gate
actually decided.

Renamed `lock_set` in the struct and in the record key, with the record's `"schema"` moved from 1 to
2 so a reader of a card two years from now can tell which meaning the key had. Nothing in the tree
parses the key back - `hb_evidence_verify()` re-hashes bytes and reads only `file` and `sha256` from
the index - so old records stay readable and keep their old key. The record's budget line moves from
5 to 6 bytes of the 560-byte cap.

`host/tests/test_gate.c` now holds the shape: the record says schema 2, it carries `"lock_set":true`
when the field is set, and it does not carry `pin_set`.

Blast radius before the change: 5 tracked files, 7 references, 0 fixtures, 0 golden files, no test
naming the field, and one generated index (`graphify-out/graph.json`) that its own tool refreshes.

Two gaps found while doing this, named and not fixed here: the SET PIN screen has no caller
(`hb_ui_show_lock(true)` appears nowhere in the tree), so a PIN can only be set from the console
(Q314, open); and the lockout counter is in RAM, so a power cycle clears the wait (closed by Q315).

## Q315: the secret was in flash and the cost of guessing it was in RAM

`hb_lock.c` kept the salt and the hash in NVS and `s_tries`, `s_rounds` and `s_wait_until_ms` in
RAM, zeroed at init. A four-digit PIN is ten thousand combinations, and the only thing making them
expensive was a counter that unplugging the device reset: pull the power after five tries and the
next five start at a 30 s wait again, so the whole search costs nothing but patience.

All three are now written on every failure and read at init. What is persisted for the wait is the
number of seconds still to run, not the deadline: the deadline is on `esp_timer`, which starts again
from zero at reset, so a persisted one would be a number in the wrong time base and would read as
expired after any real uptime. Time spent powered off does not count toward the wait, so a restart
can repeat the penalty but never shorten it. A correct PIN, a fresh set and a clear all write zeros,
so nothing stale comes back.

Proved in `host/tests/test_lock_wiring.c` (53 checks) with `hb_lock_init()` as the reboot - the
module's own load path: two wrong tries then a reboot still report three tries left; a lockout
followed by a reboot still refuses the correct PIN for the round's wait; and after a correct PIN a
reboot restores neither the tries nor the wait. Negative: with the writes removed in a copy, three
checks fail, and the one that shows the defect is "the correct PIN is refused while the restored
wait runs" - it was accepted, because the reboot had cleared the wait.

Not changed: the digit count. Four digits with a wait that survives a restart is still a small
search space; the length is a product decision, put to the owner separately.

The second gap Q310 named is closed by this commit. The first - the SET PIN screen has no caller -
is Q314 and is next.

## Q314: the SET PIN screen existed, was drawn and swept, and nobody could reach it

`hb_screen_lock_build(parent, true)` was built, rendered and covered by the sweep, and
`hb_ui_show_lock(true)` had no caller anywhere in the tree: every PIN on every unit was set from the
console, which is the surface Q309 closed was about. Settings showed "Device lock: no PIN" as read-only text
with nothing to tap.

The row carries the door now: a SET button while there is no PIN, the state when there is one, and the
callback is the only caller of `hb_ui_show_lock(true)` in the tree. A PIN set from Settings returns to
Settings, with the row refreshed, so the person sees what they changed instead of being dropped on the
launcher.

The frame found a defect the code did not show: the lock overlay has no background of its own and
`hb_ui_show_lock()` hid only the launcher, so opened from Settings the settings rows sat behind the
keypad. It hides every page now.

Proof, and what kind it is: the harness subcommand `./render lockset` presses the row's own button -
`find_clickable_with_text()` walks the live tree for the clickable object that owns the label "SET" and
sends LV_EVENT_CLICKED, so the callback is reached the way a finger reaches it - then enters four digits
twice through the pad's own key path (`hb_lock_ui_key`, the one a knob drives). It reports
`button=found`, `entry=SET PIN`, `row=PIN set`, `pin=set`, and dumps two frames the sweep puts through
the layout rules. Negative: with the button replaced by the old label in a copy, the flow reports
`button=missing` and the sweep fails four checks per board.

Reachability, stated rather than implied: the row is on the Settings page, and on a 170 px panel it is
below the fold - the page scrolls (its scroll record says so) and the frame of the page does not show
it. The proof that the door opens is the pad frame plus the flow's own report, not a picture of the row.

## Q331: the evidence writer had no lock, and the second writer forked the chain

`hb_evidence_write()` has five callers on at least three tasks and held no lock. Two writers inside
it at once both read the chain head, both appended a record over it, and `chain_save()` wrote the
later one: one record orphaned, and the next `hb_evidence_verify()` reporting "the recomputed head
does not match the saved head" on a card nobody had touched. Nothing on the glass would have said
which record was lost.

Two things, because either alone can lie. The mutex is the exclusion, taken without waiting
(`xSemaphoreTake(lock, 0)`), so a second writer is refused with `HB_ERR_BUSY` instead of parked on a
task that may hold the card. The atomic in-flight counter is the fact: it counts writers inside the
function and the function refuses when the count is already one. On the device the mutex is real; the
host FreeRTOS port returns `pdTRUE` unconditionally, so on the host the counter is what proves
anything, and it is what would catch a mutex that stopped working. Every return inside the writer
goes through one release point; the two refusals in the prologue return directly, because a refusal
must not release a lock it does not hold nor decrement a count it never raised.

Proof, both directions. `host/tests/test_evidence_lock.c` calls the real writer from eight pthreads
against a card in /tmp with a real pthread mutex behind the port, and samples the counter from a
ninth thread. Green: peak in flight 1, 35 refusals, eight records, verify reports the records agree.
Red with the guard removed in a copy of the tree (`/tmp/hb-q317neg`): peak 8, the observer seeing 2, 3
and 4 writers inside, and verify reporting the head mismatch.

What that green line does not mean, recorded because the auditor measured it: with the fork live the
chain still verified and the "exactly once" check still passed, so the assertion that catches the fork
is the counter, not the chain. This suite proves the refusal contract and the one-writer invariant. It
does not prove that the lock is what keeps the chain coherent, and a future change that broke the
chain without touching the counter would pass it. The first cut of this fix also showed
the counter at -7, one decrement per refusal, because the regex that routed returns through the
release point wrapped the two prologue refusals as well; the sign was the tell, not a leak.

## Q332: the documents now name Montserrat, and that is a record of the build, not a reversal

`docs/UI/DESIGN-SYSTEM.md` and `docs/LAYOUT.md` said the product draws Spleen; `hb_theme.c` links
Montserrat and the Spleen face tables were never brought into the tree. The documents were corrected
to what the build draws (8a682b3), which is the right fix for a document that describes the product.

The choice of Spleen was not wrong when it was made, and this entry exists so nobody reads the
correction as "Montserrat was always the intent". Spleen was named for the small panels: a 1-bit
bitmap face is the legible choice at 135 px, where an anti-aliased outline at 10-12 px loses its
stems. If the 135 px panel ever reads badly, the question to reopen is the font - convert and link a
bitmap face, with the cost that carries - not the document.

Three clauses this entry was missing, added when the correction was checked against the tree:

**Which panel.** The 135 px panel is the Cardputer, `boards/manifests/cardputer.json`, the only board
at 240x135. It is the panel the face was chosen for and the one that decides the question.

**What it would cost.** Not a conversion nobody has done: `hb_faces[]` in `docs/UI/firmware/hb_theme.h`
already carries the measured metrics for the six faces (cell heights 10/12/14/23/30/60, advances
5/6/8/12/16/32). What is missing is the six generated glyph tables themselves, the flash they take at
bpp 1, and one line in NOTICE. The measurement is done; the tables are not.

**What the scope is.** Bitmap face on the small panel only, or one face everywhere, is undecided and
is part of the question: a bitmap face at 135 px and an outline face on the larger panels is two
systems to keep in step, and one face everywhere is a legibility question on the larger panels that
nobody has measured.

## Q349 closed: the config wipe is removed, not fixed

`hb_config_erase()` called `nvs_erase_all()` on the whole config namespace - the PIN, the grants, the
case id, the AP secrets and the per-case high-water rollback counts - and nothing in the product called
it. It had no confirmation on the glass and wrote no record before it erased, so the one function in the
tree that could destroy the evidence this product exists to keep was sitting there waiting for someone
to wire it up in a hurry.

It is deleted, with its declaration, its host stub and `test_config_wipe.c`. The row closes as removed
rather than fixed: there is no defect left to fix because there is no code left to call. If a factory
reset is ever wanted it gets built then, with a confirmation on the glass and a record written before
the erase, and it will be a new row and a new decision rather than a resurrection of this one.

## The case id: namespace then counter, and the namespace slot exists from the first case

A case id is `<namespace>-<counter>`. The namespace is a fixed-width field, filled from the device's identity when
identity exists and from a constant today, so the format does not change when identity lands. The counter is the fact
and it lives in NVS.

**Why the counter is in NVS and not on the card or in the RTC.** It has to be monotonic across a reboot with the card
out and the clock unset, and NVS is the only one of the three that is true in that state. The card is the record,
never the source of the number: a card that is absent must not stop a case from beginning, and a card that is swapped
must not be able to reissue a number. A case begin is a rare event, so one NVS write per begin costs nothing that
matters.

**Why the namespace slot is in the format before there is an identity.** Two decks' cards will end up read by one
device, and a format that gains a prefix afterwards costs every case already written - ids are cited in records, in
the chain and on the station. A fixed-width field that reads as zeros today is a cheap place to stand, and filling it
is then a data change rather than a format change.

**What this decides against.** Deriving the id from the date (the RTC may never have been set), from the card (may be
absent or swapped), and from a random value (two devices can collide and neither can tell). The existing `C-U-<nnn>`
fallback stays as the shape that says the date is not part of the id; it becomes the namespace-and-counter form when
the format lands.

## The instrument must be in the same build as the thing it measures, and must see the thing itself

This is the general form; the two rules below are instances of it, and so are the three defects found in one night.

The instrument must be in the same build as the thing it measures. A check that lives in a different build from the
code it is about measures the build, not the code: a suite asserting on a function the host build compiles out sees
nothing and reports green, which is worse than no suite, because it is a green light nobody re-examines.

And it must see the thing itself, not something that resembles it. A checker that scans the tree it lives in finds
itself; a checker that accepts a format string sees a conversion where it wanted a read. Both satisfy their own shape
and neither touches the fact they were written for.

The test for a new instrument is one question, asked before writing it: what is the thing I want to know, and does
this instrument's build contain that thing, and does it read that thing and not a copy of it. When the answer is "the
host build compiles that out" or "it reads a string that stands for it", the instrument is not weak, it is measuring
something else.

## A suite never asserts what the code does when what the code does is the defect

`host/tests/test_evidence.c` asserted "a write with no case open is accepted", with the record landing in a case
nobody began, and it stayed green for as long as the defect lived. It was written to describe the tree, and the tree
was wrong - so the suite made the defect look protected. That is the worst shape a test can have: the next person
reads green and stops, and the row that says the behaviour is wrong looks like the only thing that disagrees.

The rule: a suite states the behaviour the product should have, and its comment says which behaviour it is asserting
and why the other one is wrong. When a suite is found asserting a defect, it is rewritten in the same commit that
fixes the defect, and the old assertion is quoted in the commit message so the next reader can see what was believed.

Found and fixed in `1aec5c1`, when the stopgap case went and the suite that had been describing it turned red.

## A checker that looks for a parse must not accept a format string

`host/tests/check_fields.py` first accepted a row claiming a device reader when the only site was the writer's own
format string, because that line carries `%u` and the rule was "a line with a conversion". A writer's format string and
a reader's scan both contain the conversion, and only one of them reads anything. Found by relabelling a field the
inventory already knew had no reader and watching the new rule pass it - the rule was made to lie on purpose, which is
the only way to find that kind of hole.

The rule for every checker here: before trusting it, feed it a case it must refuse, and if it accepts, the checker is
the defect.

## A suite may not depend on wall-clock timing, and a red that goes green is a row before it is a second run

The machine a suite runs on is shared and the thing it measures is not. So a suite that reads the wall clock is
measuring the machine: `test_scope` failed once inside a 56-suite sweep and passed alone minutes later with nothing
changed between the runs (queue row 38, at `0e165e6`), and no re-run can tell a load flake from a defect that moved.

Where a test genuinely needs time to pass it takes a clock it controls - the time source is passed in, not read - or
it asserts a window wide enough that load cannot cross it. Never an instant.

And nobody re-runs to green. A red that goes green with nothing changed between the runs is a defect that has not been
explained yet: it gets a row first, with what failed, where, both runs, and what would settle it. The habit a re-run
teaches is worse than the flake, because the next red - the real one - gets the same shrug.

## A guard nobody can reach is worse than no guard: replace it with a coupling

`HB_GATE_REFUSED_NO_TARGET` was added by Q417 for a real defect - a target-less call being allowed - and no call the
product can make ever reached it. Every effect `hb_gate_effect_needs_target()` names is refused by the register, the
register is read first, and so the row was dead code that read as though the case were handled. Measured, not
reasoned: radio transmit with a named target and radio transmit with none both read "refused by the register", and the
audit's a closed finding had already recorded that deleting the row left every suite green.

The row is removed. Q417's defect stays covered, and this is the part worth keeping: it is covered by the register
refusing the call before a target is ever looked at, not by a sentence about targets.

What replaces the row is a coupling assertion, and that is the general shape. `host/tests/test_gate.c` asserts that
every effect which needs a target is register-refused, and fails with a message saying the row has to come back with a
test that reaches it. Proved by mutation: adding an effect the register allows to the list that needs a target fails
the suite, 179 checks with 2 failed. So the day the design changes, the build says so, instead of a dead guard
quietly becoming true - which is the failure mode a guard hides, because it looks like coverage.

The rule: when a row, a branch or a check cannot be reached, do not keep it as insurance. Either delete it and assert
the fact that made it unreachable, or make it reachable. A guard that only looks like one is the same defect as a
checker that plants what it scans for.

**D130. The first unit burns nothing. (owner's decision, 2026-12-09)**
The first physical unit runs the firmware as it is: secure boot and flash encryption off, no eFuse bit written, no
rollback counter burned. Reasons, in his order: no board exists, so nothing in this tree is evidence for the
encrypted options; eFuse bits are one-way; and release mode (D35) needs the signer, the over-the-air update path and
the recorded key ceremony, none of which exist. Cost to reverse: nothing, because nothing is burned.

What this does not decide: moving a physical unit to development-mode encryption or to release mode is his explicit
decision at that time, taken on that unit with the ceremony in front of him, not something this tree may do on its
own. `docs/RECOVERY.md` stays true for every unit this firmware ships to, and the release target in D35, D36 and D42
is what has to exist before any unit is put through it.

**D131. The trusted key is replaced from the console, on his reading. (2026-12-09)**
`trust replace <key id> <reason>` reads `inbox/trust.pem`, needs a reason, goes through the PIN and the gate (which
records the elevation, D37), writes the chain record before the store, and refuses when the record cannot be written.
A sentence in the product that promises an action must have that action. Cost to reverse: delete the command and the
sentence that points to it; the trust module is unchanged. He can overturn this.

**D132. A checkpoint is filed on the operator's word, never on a timer. (on his reading, 2026-12-09)**
`checkpoint <file>` on the console files a station-signed head from `inbox/` into the open case, through the PIN, the
gate and the writer that refuses a blob it cannot read and writes through a temporary name and a rename. No timer: it
would write with no witness and can land mid power cut. Not done: filing on case close. The device does not sign its
own head, so a case close has no blob to file; the station's blob has to be on the card first. Closing a case stays
a separate act, and the checkpoint is filed after it by the operator. This does not settle row 17: the Evidence button
writes an operator note, a different artifact from a checkpoint. Cost to reverse: remove the one caller and the
command; the writer and its suites stay. He can overturn this.

**D133. A retired trusted key stays retired. (on his reading, 2026-12-09)**
The trust scan treats a fingerprint that a later chain record names as "old" as retired, so a store rolled back to a
replaced key reads as corrupt, not trusted. The records carry no clock, so the scan cannot tell "retired, then trusted
again" from "retired". Trusting a retired key again is therefore refused; a new key has to be used. Cost to reverse:
order the records by the case index and let the newest one decide. Q521 closed.

**D134. The rows decide the words on the axes line. (on his reading, 2026-12-09)**
The header's row count is the only decision about which axes text is drawn: the full words when they fit the rows,
the abbreviations only when they do not. A narrow panel may spend two rows on the full words, every other panel one.
The second decision, taken at draw time and asking whether the words fitted a single line, is gone; it is what made
the 170 px header reserve two rows and fill one. Cost to reverse: restore the second test in `axes_draw()`, and the
empty band with it. He can overturn this.

**D135. The terminal's bar carries one chip, and the input line is the app. (2026-12-09)**
Seven command chips were 113 px wider than the bar on a 170 px panel and 17 px on the 240 px one, so the shipped page
broke the one-line rule on four boards. The bar now carries COMMANDS, which runs the help command through the same
dispatcher a typed command uses and names all seven; every command is typed in the field, and both boards this product
claims have a keyboard. A chip per command is what was lost. Cost to reverse: add the chips back and shorten the
command names until the widest panel and the narrowest both fit, or move the chips into the body as a wrapping block
and give up the output row they take. He can overturn this.

**D136. A scope transition is a record of its own, not an effect. (on his reading, 2026-12-09)**
Q321 closed/Q532 closed: opening a scope, authorising one by token, and ending one - by the operator or by the clock - are the
state every later record is attributed to, and none of the three reached a record path. They now go through
`hb_evidence_write` as their own record type, carrying the state before and the state after, written on the
transition and not on the call: `hb_scope_active()` runs on every gate check, so a session that reads it a thousand
times with no transition adds nothing, and a session with one begin and one expiry adds exactly two records. The
condition attached to this: the record type is covered by the gate in the same commit that lands it - a record must
exist for every transition, must carry both states, and the gate must fail when either is missing. A record type
that nothing checks is the same defect class as a checker that cannot fail, and closing a row about a lifecycle that
reaches no record path by creating a path nothing verifies would be the same defect wearing the fix's clothes.

Rejected: (a) reusing an existing effect kind such as `HB_EFFECT_CONSOLE_WRITE` - cheapest, and wrong in the trail,
because a scope opening would read as a console write, and the trail is the product; (b) adding one
`HB_EFFECT_SCOPE` kind - it shifts `HB_EFFECT__COUNT`, which is baked into every token mask and into the crypto, so
every token signed before the change either fails verification or needs a re-signing ceremony, and the failure mode
of getting that wrong is a device that refuses everything on a card that was fine yesterday. Cost to reverse: move
the three call sites onto an effect kind once a re-signing ceremony exists, and delete the record type and its
checker. He can overturn this.

**D137. A plant that does not apply is a failed proof, not a pass. (2026-12-09)**
The selftest for the scope-transition checker replaced text in a copy of the source to build each broken variant, and
three of the five replacements named lines that were not in the file - so the variants were the real file, the checker
correctly passed them, and the selftest reported only that the unmodified file was fine. It looked like a passing
selftest and proved nothing about three of its five cases, which is the same defect as a checker that cannot fail, one
level up: an instrument whose broken input was never actually broken. Every plant now asserts that the text it names
is present before it builds the variant, and the assertion fires when a later change to the source moves the line -
which is what happened when the origin field landed and the plant text no longer matched. Cost to reverse: none worth
having; a plant that cannot state what it broke is a comment.

**D138. The PIN check is its own question, and the ungated record refuses before the act. (2026-12-09)**
Q361 closed named two holes in `detect reset`, and both come from the same mistake: the console's presence check lived
inside the gate call. `console_write_effect()` asked "is the console locked" and then "may the device do this", so
the one command that does not ask the gate - it writes RAM tables only, no pin, no radio, no card - also never
asked for the PIN. A serial lead on a locked device cleared the detection tables and the baseline, which is the
observation base the defensive rules count, without anyone proving they were the owner. Q333's own rationale is
that case, so this was never a design choice being overruled; it was a check placed one level too deep.

The check is now `console_pin_ok()`, a helper every state-changing console command calls, gated or not. That is the
row's F2, and it keeps the argument Q325 closed/Q327 closed made intact: the gate is still not asked for a RAM-only action,
because there is nothing for the gate to refuse.

The second hole was the order. The action ran, then the record was written through a writer that returned nothing,
so a failed evidence write left the tables cleared with no record at all - "effect, then a best-effort record" where
the gated path gets "no record, no effect" from `HB_GATE_REFUSED_UNRECORDED` before the body runs. The writer now
returns its result and `detect reset` writes the record first and refuses the clear when the record cannot be
written. For this effect that order is sound rather than optimistic: the clear is a void call that cannot fail, and
a device that dies between the record and the clear has rebooted, which empties the same tables.

Rejected: (a) F1, routing the command through `console_write_effect()` - it buys the PIN check at the price of a
live scope token for a RAM-only action, which is the "lock on nothing" the earlier commit refused, and it would make
a useful console command unusable offline; (b) leaving the order alone and only fixing the PIN - the record-after-act
hole is the half that leaves no evidence, and closing the row on the half that is easy to see is how a row comes back.
The shape the host suite cannot see is the refusal path itself: a host build has no card, so the ungated writer
answers HB_OK there, and `test_console_gate.c` says so where the vector stands rather than implying the refusal is
pinned. Cost to reverse: move the two `hb_effect_record_ungated` callers back to a void writer and put the PIN check
back inside the gate call; both are mechanical. He can overturn this.

## D130 - the sweep: a fixture that renders a directory empties it first

The files frame said "14 of 26 shown" over a fixture of 25 on all five boards, and the sweep counted it as five
failures for a day. The extra entry was the log's own `logs` directory, left in the fixture's root by an earlier run:
the scene removed the 25 names it knew about and left everything else, so the count row - the thing that frame exists
to measure - was a function of what the last run wrote. A frame whose content depends on history is not a frame, and
the row count made it look cosmetic.

Every harness fixture that renders a directory empties the directory it renders before it fills it, and takes the
count from what it created rather than from what it found. The files scene and the UTF-8 branch both do this now; the
two probes that build a card (`installprobe`, and the volume the render gives itself) use a per-process directory, so
they cannot inherit one either. Anything new that lists a directory follows the same rule, and the reason is here
rather than in a plan. Cost to reverse: nothing - a fixture that does not own its directory has no other guarantee.

## D131 - a case opens on a chain the device has checked, or it does not open

`hb_evidence_case_begin()` reset the chain cache and wrote the package without ever asking whether the chain it was
about to file into held together. The reset is why the next reader re-read the state, so every surface downstream
believed the open had looked. Nothing had: a case could be opened on top of a chain whose records no longer hashed,
whose index was short, or whose state was unreadable, and the only signal was a read-only flag set later by a write
attempt.

The open now runs the same check the operator's verify runs, before it touches the card, because the package write
truncates `case.json` and a refusal after it would damage the case it refused to open. Every verdict refuses except
`HB_ERR_NO_RECORDS`: the first open of a case has no records, and "nothing recorded" is a state, not a failure. The
refusal keeps the verifier's own sentence so the screen names the link - which record, which file, which check -
instead of saying a case could not be opened.

The one way past it is `hb_evidence_case_begin_unverified()`, which is the console's `case unverified` word and
records in the case itself that it was opened on a chain the device could not vouch for, with the reason. The check
therefore has two outcomes that are both visible in the record: opened because the chain verified (or held nothing
yet), or opened by an operator who was told it did not. Cost to reverse: an ordinary open of a case with records now
fails on a card this build cannot vouch for, which on the host is every such card - the suites that re-open a case to
force a chain re-read use the override, and that is the honest description of what they are doing.

## D132 - a record that cannot be written is absent and named, never half on the card

Item 25's first question: what happens when the card fills mid-write. The two writers answer it in different ways
today, and the difference is the decision.

**The record path is already atomic.** `hb_store.c:144-157` writes to `<path>.tmp`, requires `fwrite` to return the
full length, then `fflush`, then `fsync`, and only then renames; a short write or a failed flush/fsync removes the
temporary file and returns an error, and the rename is never attempted. So a full volume cannot leave a half-record:
the card either gains a whole record or gains nothing.

**What it cannot do is say why.** The failure comes back as the generic `HB_ERR` (hb_store.c:152-156), the same value
an I/O error returns, so the page cannot tell "the volume is full" from "the volume refused the write". A person
standing at the device with a full card and a person with a failing card read the same sentence, and neither is the
sentence the log path already knows how to write.

**The log path is where the room is kept.** `hb_log.c:192-220` stops writing at 512 KB free with 64 KB hysteresis,
counts the drop, closes its handle, and says so on the ring in both directions; a volume it cannot measure is treated
as full. That floor is the reservation the record needs, and it is why the record writer does not have to reserve
anything itself.

Decision:

1. The record write keeps its atomic shape. Nothing about a full volume may produce a partial file, and the rename
   stays the commit point.
2. A write that fails for want of space returns a distinct result, not `HB_ERR`, so every caller can name it. The
   distinction is made where the errno still exists - at the `fwrite`/`fsync` that failed - and not by asking the
   volume afterwards, because the volume's answer changes while the question is asked.
3. The page says it in the log's own words. The log already prints "storage under 512 KB free: the log stopped
   writing to the card"; the record's refusal says the same thing about the record, in the same shape.
4. The floor is not duplicated. The log keeps the reserve; the record writer refuses by name when it arrives at a
   card that has none left.

Cost to reverse: callers that treat every failure alike now have a second value to handle, and a caller that ignores
it still behaves as it does today - the record is absent, not partial. The failure this prevents is the one that
cannot be seen: a record that looks written on the page and is not on the card.

## D133 - the tool library is signed by the one key the device already trusts, and updated without it

Item 25's second question: how the library is signed and updated. The tree answers most of it, and the answer is
"the same way the manifest is", which is worth stating because the alternative - a second signature path - is exactly
what the crypto header refuses to have.

**One signature path.** `hb_crypto_verify_msg()` (hb_crypto.h:58-61) is ECDSA P-256 over SHA-256, and the comment
above it says why there is only one: "the manifest check and the scope token both go through here: one signature
path, because a second one is a second thing to get wrong". A library is a third artefact on that path, not a
fourth mechanism. The DS peripheral on this part is RSA-only (DECISIONS, the sealed-form entry), so there is no
hardware ECDSA to accelerate it - the library check is software verification, and its cost is a boot-time cost that
has to be measured rather than assumed.

**One key, and it is the device's trust root.** `hb_trust.h:1-20` holds one signing key, on first use, with the
chain record written before the key is accepted, and five states that are decided at boot and never re-decided by an
install path. So a library does not carry its own key and does not establish trust: it names the `key_id` it was
signed with, and a device in `HB_TRUST_UNPROVISIONED`, `LOST` or `CORRUPT` refuses it by the sentence that state
already produces (hb_trust.h:49-53). A library signed by a key the device does not hold is a refusal with a reason,
not a first use.

**Updating the library never updates the key.** The library is replaced as a signed artefact; the key moves only
through `hb_trust_replace(key_id, pem, reason)`, which is a person's action with a recorded reason, not something an
update path can reach. That is the whole point of the trust state being decided at boot: an artefact that could
rotate the root would make the root's protection decorative.

Decision:

1. The library is signed with the same ECDSA P-256 key and verified through `hb_crypto_verify_msg()`. No second
   signature scheme, and no per-library key.
2. The signature covers the library bytes exactly as the manifest's covers the manifest's, and the `key_id` travels
   with it; an unknown `key_id` is `HB_ERR_MANIFEST_KEY`-shaped (a named refusal), not a generic error.
3. A library that does not verify is refused before anything is loaded from it, and the refusal is the trust state's
   own sentence, so the page cannot invent a second wording for the same condition.
4. Key rotation is `hb_trust_replace()` with a reason, never an update path.
5. The verification cost is measured on the device before the library path is called free; a boot-time ECDSA verify
   in software on this part is a number nobody has taken yet.

Cost to reverse: the library format gains a signature and a key id, so libraries built before this decision are
refused by name rather than silently accepted - which is the direction a signature has to fail in.

## D134 - the sealed form is our own container, and nothing in the tree seals anything yet

Item 25's third question: our own container or a filesystem-level scheme. Reading the tree first turned up the fact
that decides it, and one that has to be said plainly.

**The sealing path does not exist.** `grep` for AES, GCM or the word "seal" over `components/qareen/src` returns
nothing: there is no sealing code in the tree. mbedTLS has both enabled (`sdkconfig:2358` `CONFIG_MBEDTLS_AES_C=y`,
`sdkconfig:2364` `CONFIG_MBEDTLS_GCM_C=y`), and DECISIONS records the design - "the card encryption root is an eFuse
HMAC key (purpose 8) burned at provisioning", "metadata and the evidence chain stay plaintext while artefacts are
sealed" - but nothing implements it. So this decision is the first implementation, not a change to one, and any
report that calls artefacts sealed is describing a decision.

**A filesystem-level scheme is not available to us.** The card is FAT (`/storage`, the device's own flash partition;
Q578), which carries no permissions, no ownership and no metadata we could use to mark an artefact as sealed; and
DECISIONS already requires that a client can verify the record without our tooling, which a filesystem scheme would
make depend on the client's filesystem driver.

Decision: our own container, one file per artefact, in three parts.

1. **A plaintext header**: magic, container version, the `key_id` the artefact was signed with (D133), the plaintext
   length, and the SHA-256 of the plaintext. A client reads the header without a key and learns what the file is.
2. **The sealed payload**: AES-GCM over the artefact bytes, the key derived from the eFuse HMAC key (purpose 8) and a
   per-file nonce carried in the header. GCM rather than CTR because the tag is the difference between "sealed" and
   "sealed and unmodified", and an unprovisioned part refuses by name (DECISIONS) rather than falling back.
3. **The record keeps the plaintext digest**, so the evidence chain proves what was sealed without holding the key -
   the same reason the metadata stays plaintext.

The container is written the way every other file in the tree is written: `<path>.tmp`, full-length `fwrite`,
`fflush`, `fsync`, then `rename` (hb_store.c:144-157), so a full card leaves no partial container and D132's rule
holds for sealed artefacts too.

Cost to reverse: containers written by this decision cannot be read by a build without it, and the nonce and version
in the header are what a later scheme would have to keep honouring. The alternative - sealing later, after artefacts
are on cards in the field - is the one that cannot be reversed at all.

## D135 - a tool the board cannot run is hidden and counted; a tool that refuses is recorded

Item 25's fifth piece: the filtered tool library "with every refusal recorded". Read at 602b127, the filter already
has two surfaces, and they must not be conflated - that conflation is what would make the record noise.

**Capability filtering hides, and counts.** `hb_caps_app_available()` (hb_caps.c:93) decides whether this board gets
an app at all, the launcher skips what it refuses (screen_home.c:176) and counts what it skipped
(`hb_caps_hidden_count()`, hb_caps.c:102, screen_home.c:154), and the count is what the note carries. Nothing was
asked for on that path: the tile was never drawn, so no person asked and there is nothing to refuse.

**A launch that is refused is recorded and named.** `hb_app.c` keeps the last refusal sentence for the page (Q364 closed)
and answers six distinct refusal codes (Q193), logging each with the id and the reason (hb_app.c:90-105, :153-167).
That is the path a record belongs on, because a person asked for a tool and the device said no.

Decision:

1. The two surfaces stay separate. Hidden means the board cannot run it and nobody asked; refused means somebody
   asked and the answer was no.
2. Every refusal is recorded, with which of the six codes it was and the id it refused. A refusal that reaches the
   page without reaching the record is the failure this decision exists to prevent, because the page is a moment and
   the record is the evidence.
3. Hiding is counted, not recorded as a refusal. The count is already carried for the note; a refusal line for a
   request nobody made would make the refusal record unreadable, and an unreadable record is how a real refusal gets
   lost among false ones.
4. The filter reads capability, not the manifest of the moment: `hb_caps_app_available()` is the one place a board's
   answer lives, so a tool cannot be available in one surface and refused in another.

Cost to reverse: an operator who wants to know what a board *could* run reads the capability register rather than the
refusal log, and the log stops being a list of everything the device lacks. That is the point: the log is what
happened, not what could not.

## D136 - the sealed record is a versioned surface, and an unknown version is refused by name

A record written by this build has to be readable by the next one, so the sealed record's shape is a compatibility
surface and it carries a version byte that is read before anything else. The body's digest appears twice - in the
record header and in the container header - and the writer asserts they are the same number before the record is
written, because two digests that disagree are a writer bug no reader should have to arbitrate.

An unknown version is refused by name (`HB_RECORD_ERR_VERSION`), not parsed as the current one. No shipped build has
ever written a sealed record, so version 1 is the first format and there is nothing older to migrate; the rule exists
for the next format, not for a lost one. If a future change cannot be read back by the build that wrote it, the
decision for that change says so explicitly, and a clear refusal is worth more than a silent misread.

The three checks are not interchangeable and the format keeps all of them: the tag is keyed and is the only check an
attacker cannot satisfy; the container header's digest is a hash of the plaintext, so it cannot be recomputed from
ciphertext and it sits in the AAD, where changing it breaks the tag; the record header's digest sits outside the seal
and therefore catches the device being wrong (a writer that sealed the wrong plaintext, or an edited header), not an
attacker being clever. Removing the second to make the first the whole story would be tidiness bought with coverage.

Cost to reverse: a reader that guesses at an unknown version would open records it does not understand and report a
shape it invented. Refusing costs the ability to open a record from a build this one does not know, which is a
support question; misreading costs the evidence.

See `docs/FORMATS.md`, "The sealed record (QREC, version 1)", for the layout.

## D137 - a record on the card is sealed or it is refused, and the reader decides from the bytes

A plaintext record is not evidence: anything that can write a file can write one, and a reader that accepts it has
no way to tell the device's record from an editor's. So the record the device writes is sealed (D134, D136), and a
reader that meets a record which is not sealed refuses it by name, naming the record rather than the file.

That is a refusal, not a migration, and the reason it can be one: no shipped build has ever written a record. No
board has been flashed, so there are no plaintext records on anyone's card to strand. If that were not true this
decision would be wrong, and it says so here so the next reader can check the premise instead of inheriting the
conclusion.

The reader answers from the bytes and is told nothing by the writer. The first bytes decide: `QREC` with a version
this build reads is a sealed record and goes through the container; a body that opens with `{` or `[` is a plaintext
record and is refused as one; anything else is not a record at all. A writer that stopped sealing would be caught by
the reader on the next read rather than by a flag someone has to remember to set.

Cost to reverse: a card holding plaintext records from a build this one refuses needs an explicit import path that
says what it is doing with unauthenticated bytes. Refusing costs that import path; accepting silently costs the
distinction between the device's record and a text file.

## D139 - a console write's authority is presence, and the session that proves it ends on its own

Q589 closed found this the hard way: with CONSOLE_WRITE taking a scope token, every console write on a device with
no engagement was refused, including `ap on`. The AP carries the transfer page, the transfer page is how a signed
scope token reaches the device, and the token was what the gate demanded before the AP could come up. A fresh
device could not reach its own transfer path. The only thing that broke the deadlock was the card-copy bootstrap in
hb_web's inbox write, which accepts the management token because the inbox is where a token arrives.

So the authority is presence, not an engagement. A console write is a change to this device by the person holding
it - the AP, the trust key, the baseline, the detection tables - and none of those acts on anybody else. "The person
at the device did" is the true sentence for every one of them, and "an engagement authorised this" was never true.
This is not a loosening: presence is re-derived from the lock by the gate (D138's mechanism), it lapses after two
minutes, and it is cleared when the device locks.

**The session is the other clock.** An unlocked console refreshes presence on each state-changing command, so a
session that never ended would be a standing presence grant on the AP, the trust key and the baseline. The session
therefore ends after 300000 ms with no input, and a typed `lock` ends it too. The two clocks are different and
neither replaces the other: the session bounds the session, the lock's window bounds presence, and the tighter one
wins - an operator may read this decision and conclude the session timeout is what bounds presence. It is not.

Cost to reverse: a console write on a device with an owner now requires presence where it used to require an
engagement, so a remote operator with a token and no one at the device can no longer change the device's own
settings. That is the point, and the card copy's management-token path stays open for the case where the operator
cannot be at the device.

## D140 - an effect may accept more than one authority, and the record has to say which one it was

Q591 closed: on a device with an owner the card copy accepted a token signed by the trusted key and the press asked
for nothing, while the web path asked for the management token. CARD_WRITE's set is now
{presence, management_token}: presence because the owner is standing at the device, the management token because an
operator on a browser cannot prove presence, and the two entry points are named here so nobody later assumes one of
them.

The scope token is out of the set. It was in it because the card write used to be reached by an engagement; no caller
in the tree offers it, and an authority nothing uses is a branch nobody measures.

**Why a disjunction is allowed at all**: a policy that says "either" has a weaker branch, and the weaker branch is the
one everyone takes. It is safe here only because the record names which authority allowed the action, so an auditor
counting card writes by authority can see whether the token path has quietly become the only path. A disjunction that
disappears into a yes is how the original defect happened. Three conditions, held from here on: every
multi-authority effect lists its set explicitly in the table, the set is justified here, and there is one plant per
authority - CARD_WRITE has a presence plant and a token plant, not one plant and an assumption.

**Presence is not a skeleton key.** It skips the scope and the token, which it has neither of, and it does not skip
the register, the image, the target check or the capability bits - a card write still needs the NFC bit. It is placed
after those stages for that reason, and a presence claim with nothing proved is refused at the authority stage.

**The probe that measured it had to be fixed first.** The install probe held the button handle it found before the
loop and read the page's labels after each press, so a page that rebuilt itself left the second press on a thrown-away
object - and a refusal, a successful install and a page that navigated away all read the same. It now re-finds the
button on every press and reports the outcome: whether the press reached the verifier (only the verifier writes
hb_scope_last_refusal()) and how many times the gate refused. Both directions are measured, because a press that never
reaches the gate looks like a pass on the allow case and like nothing at all on the refusal case.


## D141 - a two-button board: the User button moves, BOOT activates, a long BOOT goes back

**Decided 2026-12-10, after Q600.** The t-display-s3 declares no control surface and has two buttons - BOOT on GPIO0
and User on GPIO14. The driver that fixes it needs a mapping, and the mapping is decided against the bar the tree
already draws rather than against a new one.

- **Short press, GPIO14 (User): moves.** On a page whose navigation row has two or three values, this is the same move
  the encoder's rotation produces: `HB_KEY_NEXT`, wrapping at the end of the row. It does not activate, because a board
  with two buttons cannot afford a button that both moves and commits.
- **Short press, GPIO0 (BOOT): activates** the focused control - `HB_KEY_PRESS`. This is the only commit on the board.
- **Long press, GPIO0 (BOOT): goes back** - the header's back control, which is where every app page already exits.
  BOOT carries both because it is the button a hand finds without looking, and because the alternative - long-press on
  the move button - makes the one button that navigates also the one that leaves the page.

**Why not a menu on the move button**: the bar is the page's own navigation, and every board with more inputs already
drives it. A second interaction model for one board is the per-board exception the four-page split was kept global to
avoid.

**The hazard this mapping accepts, named rather than discovered later.** GPIO0 is the strapping pin. A reset that
lands while BOOT is held - a brownout on battery, a watchdog, a hand that resets it - puts the chip in download mode,
and the symptom is a dark screen that a power cycle does not clear because the ROM is waiting for a flash tool. The
back gesture is therefore the one gesture that can leave the device looking dead. Accepted for the ergonomics of a
two-button board, with two mitigations: the long-press threshold for BOOT is set at the short end of the range, because
the window in which a reset can catch a held button is the window the button is held; and docs/FLASHING.md carries the
recovery written for a person holding the device - press RST and let go of BOOT.

**What this does not claim.** No board was in hand: the mapping is compile-verified and frame-verified only, and the
long-press timing is a number chosen in the driver, not measured on hardware. The debounce and the repeat for a held
move are the encoder driver's, reused rather than invented.

**On the mission screen's five pages, short BOOT does nothing on four of them, and that is the design.** The pages are
read-only: STATE, COUNTS, RECORD and OWNER draw values, and CAVEAT draws one paragraph. There is nothing on them to
activate, so a short BOOT on those pages is a press with no action - not a broken press, and not a gap for a later
change to fill. It is written here because the honest reading of "BOOT activates the focused control" is that a page
with no control has nothing to activate, and the dishonest repair is to give a read-only page an action so that the
button appears to work. The move (short User) is the only press those four pages answer; the fifth page answers
nothing at all, because a paragraph has nothing to focus.

## 2026-12-10 08:02 EET - serial input backend uses USB CDC, not the console's UART

The serial input backend (the fourth reader behind `hb_hal_input_present/init/poll`, first board t-display-s3) reads the
S3's native USB CDC as a second port. Rejected: reading from the console's own UART0 driver, because the console is the
channel used when the UI is broken and coupling UI input to it makes one failure take both, and because two consumers on
one port is the "two things claiming one channel" defect. Rejected: a second UART on free pins, because free pin pairs
exist on some boards and not others and the point of serial first is that it needs no new hardware on any board.
Open before the file exists: which boards expose native USB rather than a bridge chip, from vendor sources per board, and
whether a second CDC instance coexists with UART0 without byte loss under load, measured rather than assumed.

## 2026-12-10 11:52 EET - the security baseline: Secure Boot v2, XTS flash encryption, one HMAC_UP key

Decision, and it is the project's, not a component's: Secure Boot v2 with RSA-PSS 3072; flash encryption in the
XTS-AES-128 mode rather than the older two-block AES-128 scheme; an eFuse HMAC_UP key on KEY2 that serves both the
PIN verifier and NVS key derivation; KEY3 for the DS peripheral's signing identity; KEY0 for the boot digest; KEY4
kept as the rotation spare; KEY5 unusable for XTS because of the block-9 quirk in Espressif's own block accounting.

The trade, stated here rather than in a footnote: XTS costs one key block, and taking that block is what frees the
one HMAC_UP needs - so the margin is bought with half the XTS key length, 256 bits instead of 512. The alternative
was a two-block AES-128 scheme with a longer key and no room for an HMAC key that software can use and never read,
which would have meant either a key partition (readable by anything that can read flash) or no NVS derivation at
all. The HMAC key is worth more than the key length, because a key that software can use and cannot read is the only
kind this design can keep.

Block accounting is to be verified against Espressif's published table for the exact part before anything is
burned, not from this paragraph. The irreversible consequences, in the order they become irreversible: KEY0 and the
secure-boot digest are written once and a wrong image thereafter means the device does not boot at all; XTS mode is
chosen at the first encryption pass and cannot be changed without a full erase; the HMAC_UP key is unreadable
forever once written and every PIN hash and NVS key depends on it. No eFuse is burned on the development board:
the path is built, tested and documented against a sacrificial board, and burning is a separate, reviewed act.

Why this is the floor rather than a feature: without secure boot, everything above it is a preference. Anyone with a
cable can flash a build whose terminal has no permissions, whose lock never asks, and whose evidence chain starts
wherever they like.

Partition consequences, applied in the same change: the internal FAT volume is flagged `encrypted` (the flag must be
set before the first encryption pass or a later change costs a reformat, and there is no fleet to reformat yet); the
SD card is not covered by flash encryption and the design says so; the 4 KB nvs_keys row C01 added is now the DS key
blob store, because HMAC-based NVS derivation uses no key partition, and losing the DS blob would end the device's
identity rather than merely weaken it.

## 2026-12-10 12:09 EET - write authority is device state, not a property of the credential

Remote card write does not become a property of the credential. The device boots unprovisioned and accepts a write;
the first verified install closes that state permanently, and reopening it needs a local act carrying a secret.
Authority to write is therefore a property of where the device is in its life, not of what the writer holds.

The cost, stated: two device states and one write path, instead of two write paths. Every write surface has to read
the state before it writes, and a device that has been provisioned and then loses its card is a device whose state
must be re-established by a local act rather than by the card alone. The benefit: a stolen token has no write
authority after provisioning, so the thing an attacker most wants - a way to put bytes on the card from a distance -
stops existing rather than being guarded.

What it depends on: that the "first verified install" is a moment the device can recognise without trusting the
writer, and that the local act carries a secret the device holds and the credential does not. If either turns out to
be untrue, this decision reverts to two write paths and the row that named it comes back.

Commissioning is the target for the phase after the console harness, not an emergency. The two small fixes proceed
now without waiting for it: the inbox size and count cap, and the install press reading a fixed filename. Their
register rows stay as they are.

## 2026-12-10 12:09 EET - the Evidence button records what the device observed, not what the operator did

The Evidence button records what the device observed, not a sentence about the operator's conduct. The fixed
sentence "operator note: passive survey, no active testing performed" comes out. In its place: the scope id in
force, the effects recorded in this case, and the count of denied actions.

The reason: the device cannot know whether active testing was performed. An entry that asserts something the device
cannot verify is worth less than an entry that says what it saw, on a chain whose whole value is that it is
trustworthy - and a chain with one unverifiable sentence in it is a chain a reader has to argue with.

The cost: the record no longer carries a sentence a reader can quote as an assurance of good conduct, and anyone who
wanted that sentence has to read the effects and the denials and draw the conclusion themselves. The benefit: every
field in the record is something the device witnessed.

What it depends on: the host-side record buffer that lets the scope id, the effects and the denied count be
assembled and asserted before the record is written. That comes first, as already ordered. If the buffer cannot
carry those three facts without inventing one, this decision reverts to a record that names only what it can carry.

## Q682: the gates workflow is bounded, and only the newest commit per ref runs

Decision: every job in gates.yml carries timeout-minutes, the CBMC runner bounds each proof with a wall-clock limit
(PROOF_TIMEOUT, 600 s by default) and reports a hung proof as "TIMED OUT" under its own name, and the workflow has a
concurrency group on workflow and ref with cancel-in-progress.

Why: twelve gates runs sat in_progress for hours on one hung proof, each holding a runner for the platform's six-hour
limit, and nine more queued behind them with no runner, so nothing new could start and the site did not update. A proof
that cannot finish and a proof that never ran looked the same as "still running". The queue must not be able to grow
without bound, and a red for a commit nobody is looking at is worth less than a green for the one they are.

Not claimed: that any proof is slow because of its bound; the 600 s default is a ceiling picked to be well above a
healthy proof, not a measurement. cbmc is not installed on the development box, so the timeout path was exercised
against a stand-in command, not against cbmc itself.

## 2026-12-11 - a page may not use a verb about the device, nor offer an input it cannot take

Nothing on a page may use a verb about the device's state unless the device is in that state, and nothing on a page may
offer an input the device cannot take. Both are the same rule seen from two sides: the page describes what is true now,
or it says what it can do.

Three times it has been needed:

- **TURN TUNE** was drawn on the radio page while no scan held the radio, so the row offered a verb the device was not in a
  position to perform.
- **TUNED TO 433** was a gauge drawing a trace over nothing - a reading presented as a measurement before anything had
  measured.
- **The terminal's field on a rotary board** (Q722) was a text box nothing could fill: a rotary encoder delivers a
  character's press as PRESSED on the editable field, so every character ran the help command and the field stayed empty.
  The page now asks the input layer whether a character can arrive (`hb_input_can_type`), not whether the board has a
  keyboard, because the answer changes the day a serial, USB or BLE keyboard backend lands and the page must not change
  with it. Where no character can arrive, the field is not drawn; a row that says what the board does stands in its place
  and a press on it lists the commands.

The test of whether the question was asked in the right place is that the answer can change without the page being
edited. A page that asks the board asks the wrong layer.

## 2026-12-11 - a page opens with the ring on its first action, not on its body

Ten of the in-build pages name a press as the page's first action while the page opens with the ring on its body, and on a
rotary board that press is the one LVGL's encoder path swallows when the focused object is scrollable - which every app body
is. The sheet therefore assumed an input the board does not deliver, and the owner met it as a press that does nothing.

The NFC page never had the problem, and it is the example the convention is taken from: it opens with the ring already on
its first action. Every page built through `hb_app_panel()` now does the same, in one place - `page_actions_join()`, after the
page's actions have joined the group and before the first frame is drawn. The body is still the page's first row for reading
and a turn reaches it; it is simply not where the ring starts.

What this does not do: it does not make a press on the body do something. That is the safety net in the input layer
(`hb_app_forward_press()` on the rotary press edge, `body_key_cb` on the keypad), and it stays, because a page written later
can still put the ring on its body and must not be the one that feels broken.

Tested: sweep 315 frames, 0 failed; `hold`, `operable` and `page-state` green with it. The two gates red at this head
(`editing`, `terminal-record`) are red without it, and are filed as Q726 and Q727.

## 2026-12-11 - what the settings page says instead of a bitmask, and no document references on glass

Two copy decisions, both the owner's, taken against the UI-COPY-01 rule that a user-facing screen names nothing
from the source:

- **The permissions row counts what the app asked for, not what the system holds.** `app_settings.c` drew
  `0x%08x` of `hb_perm_granted()` under the label "Granted mask", which is the system's internal bitmask shown to
  the person holding the device. The row becomes "Permissions" with a value of the form "3 of 4", and when
  something is missing a detail line names it - "not granted: write". The question a person has is whether this
  app got everything it wanted, not what the total grant mask is, and "3 of 4" fits a 170 px panel.
- **"specification 12.2" goes.** A document section reference is a note to us, not a theme name. The Theme row
  keeps a real value if the theme has a name to show; if it has nothing to say to the operator, the row goes and
  the page is one row shorter.

Both are two-line changes at one site; neither is landed yet. Recorded here so the copy pass does not have to
re-derive them.

## 2026-12-11 - on a narrow panel a summary row carries a value and nothing else

The settings page had one row of room to spare and not two: adding "Not granted: <name>" under the permissions row
put the body 2 px past its box on the three 170 px panels and the scrollbar check refused it - "the container at
[20, 159, 147, 194] has -2 px below its box and draws a bar 29 rows tall" on a body of 26 rows. So the permissions
row carries the count in its value and nothing else: "Permissions 3 of 4". What is missing is said where the
operator can act on it, on the app's own page, not on a summary screen with no room to explain it.

The rule this leaves behind: a summary row that needs a second line to be true is the wrong row for that panel.
Two lines of copy are a layout change on a 170 px panel, not a copy change, and the check that caught it is doing
exactly the job it was written for.

## 2026-12-11 - the sheet takes ASCII for the breadcrumb separator and the middle dot

The sheet draws breadcrumbs as `QAREEN › RADIO › NFC` and pairs as `PN532 · PRESENT`; the pages draw `>` and `-`. The
question was whether the pages adopt the sheet's glyphs, and it turned on whether the built font carries them.

Measured, not assumed: the four Montserrat sizes the theme uses (10, 12, 14 and 16, `hb_theme.c:20-27`) carry 62
codepoints each - the ASCII range - and neither U+203A (the chevron) nor U+00B7 (the middle dot) is among them. So
adopting the sheet's glyphs means rebuilding the font, and the smallest board projects about 30 KB of headroom:
flash spent on two punctuation marks is flash not spent on a feature.

Ruled: the sheet takes ASCII. `>` and `-` are the set's own characters from here, for all 35 screens, and the
comparator scores them literally - which is what makes every breadcrumb line read as a difference until the sheet
catches up. If a future build has flash to spare, the decision is reopened by rebuilding the font, not by drawing
characters the font cannot carry.

## 2026-12-11 - no digit on the glass

The lock page used to draw four bordered boxes holding the digits as they were entered. The sheet draws four dots
and a keypad. The difference is not decoration: a digit drawn on the panel is a PIN someone reads over a shoulder,
and the console is a device people use standing up in a room.

Ruled: the lock page draws dots, one per digit, filled once its digit is set and ringed where the cursor is. The
digits are never drawn as characters. The keypad's accent marks the key carrying the digit under the cursor, which
is the only key whose highlight means anything while a knob is turning a digit, and the digit itself stays in the
firmware until the PIN is hashed.

This is a rule about this device, not a note about this screen: no page draws a PIN digit, a passphrase character or
a key's own bytes as characters. A page that needs to show that something was entered shows how many, not what.

## 2026-12-11 - a gate may never rank an unknown as safer than a known

The state, found while answering where a running-image digest would come from: the gate refuses on the boot state, and the
device path supplies no running-image digest, so a provisioned board reports UNVERIFIABLE and refuses every gated effect
while a board with no manifest reports ABSENT and is allowed. The security machinery is dead on exactly the boards that
were set up for it and open on the ones that were not. Nobody designed that. It fell out of a NULL digest meeting a gate
that treats "could not check" as worse than "nothing to check".

Ruled: an unknown is never the safe side of a decision. Where a check could not run, the answer is the cautious one and it
says why - not the permissive one, and not silently. The same rule as a green that was never measured: a verdict nobody
measured is not a pass, and a check that could not run is not a device with nothing to check. Both are "I do not know", and
"I do not know" never opens a door.

This is a rule about gates and about screens. A page that cannot answer draws unmeasured rather than OK; a gate that cannot
verify refuses rather than allows; and where the refusal is worse for the owner than the permission would have been, that is
a decision for them to make with the trade in front of them, not a default that silence picks.

## 2026-12-11 - a boot line describes the state, never the cause

The first draft of screen 1's SOFTWARE line was "the board never checks its own software". It is true today and it is a
sentence about the firmware, so it becomes false the day a running-image digest exists - and a boot screen that has to be
edited to stop lying was lying. The same shape applies to every line on that screen.

Ruled: a line on the start-up check describes the state and its consequence. The cause belongs in the register, where it can
change without a page being rebuilt. So SOFTWARE reads "software not measured" / "so this says unmeasured, not verified",
and the fact that nothing measures the image lives in Q553, Q730 and Q732 where it can be closed.

Two lines on that screen are copy decisions with their reasoning, and they are the model for the rest: SETTINGS says
"settings could not be read" and names what the device runs on instead, because a store that cannot be read leaves the
permissions at their default and that default is a grant (Q734); PIN SET says "the PIN store did not answer" / "the console
runs unlocked until it does", which is the most unpleasant line on the screen and is the only place the owner would find out.
Neither is softened later without this paragraph being answered first.

## 2026-12-11 - a red callers gate is the checker being right

Two temptations, both wrong, and both of them showed up in one commit. Adding a function whose only caller is on another
branch left three definitions with no caller: the fix is to land the caller or leave the function with the branch that uses
it, not to write a call site so a checker goes quiet. An invented caller is a lie a grep cannot catch, and an API on a branch
with no user on main is a second copy waiting to drift.

Ruled: a definition lives where its caller lives. When the callers gate is red, the answer is one of those two, never a
placeholder call and never an entry on a baseline list.

## 2026-12-11 - no offensive capability, ever

The owner's answer, after asking whether the device has a firewall and hearing that it does not: the countermeasures are
defence, defence stays, and the firmware is not something that attacks - it watches and defends.

Ruled, as a standing rule rather than a preference: this firmware never sends a frame at a target. No deauth injection, no
jamming, no beacon flooding, no association attacks, nothing that transmits for the purpose of affecting another device.
The detection modules count, draw and record what they see and never transmit in response - the defence app's own shape is
now the requirement rather than a description of what it happens to do.

A future module that would send a frame at someone does not get built. If someone asks for one, the answer is this
paragraph, and the answer does not depend on how the request is framed.

## 2026-12-11 - a branch is one fix or one screen, and it dies when it lands

The repository reached eleven branches in a day, six of them merged and forgotten, and the owner went to look at it and
found a week of work that existed in one sandbox and nowhere else. Two failures in one: branches nobody could name the
purpose of, and work that lived only where nobody could fetch it.

Ruled:

- A branch exists for one fix or one screen. Its name says which: `fix/<row>`, `screen/<n>`, `harness/<what>`. A branch
  that needs "and also" in its description is two branches.
- It is deleted when it is merged. Merged and still present is the default state this rule exists to prevent.
- Unmerged work lives no longer than a week without a register row saying what it is waiting for. `khawf/attack-foundation`
  is the example that survived this long because nothing named it.
- Work is pushed at every point where it would be reported, not at the end of a stretch. A sandbox is not durable and a
  bundle that was never sent is a day of work with one copy.

## 2026-12-12 - a check that reports a thing absent must show what it looked at

`check_device_compile` printed "build/compile_commands.json is absent" for two CI runs and every local set while a
ten-megabyte file sat in the tree: `ROOT` was used exactly as `QAREEN_ROOT` gave it (`../..`), so every path it built was
relative to the working directory and every entry in the file was absolute. Nothing matched, and the gate reported the
one thing it had not tested - absence (Q812).

Ruled: a check that says "absent", "missing", "not found" or "no such" prints the exact path or pattern it tested, and
whether that path existed. Where it cannot print one - because the thing is a set, or a shape, or something it did not
name - it says it could not. Absence is the one claim that is indistinguishable from a real absence, so it is the one
claim that has to carry its own evidence. A path printed beside the word is the difference between "it is not there" and
"my search was wrong", and only one of those is a fact about the tree.

## 2026-12-12 - a suite that cannot state what it assumes passes or fails on where it runs

`test_log` failed four checks in CI and passed every one of them here, on one binary. It called `hb_log_init()` on
`/tmp/hb-tests-card`, which the suite never made: on this box an earlier run had left the directory behind, so the ring
opened on someone else's card; on a fresh CI runner the open failed and every check after it measured that failure. Both
answers were worthless. The green was not evidence the log worked, and the red was not evidence it was broken (Q821).

Ruled: a suite creates the state it assumes before it asserts anything about it. A directory, a log, a config file, a
counter, a cache - if a run could leave it behind, the suite makes it or removes it first, and says so in the code. The
rule is not about `/tmp`; it is about the difference between a result and a coincidence. A suite that inherits its
starting state is not testing the product, it is testing the box it happened to land on, and the same binary will give
two answers and no information.

Swept at Q822: 81 suites, 32 of them touch a file, a directory or an environment variable. 25 remove and remake their
root with `rm -rf && mkdir -p`, one makes a fresh `mkdtemp` per run, `test_log` was the 27th and is fixed, and the
remaining six only read - repo sources, fixtures, or a knob. Same class, one layer out: four suites opened
`../tests/fixtures` and one `../../main/Kconfig.projbuild` relative to the working directory, so they too passed on the
directory they were started in. The runner now sets `HB_FIXTURES` to an absolute path, which every suite already
honoured as an override, and states it rather than inheriting it from `cwd`.

## 2026-12-12 - a record that starts from less must say how much less

The runner's resume file is the record of which gates have run at which tree. It has now lost that record twice by two
different routes. Q688: a second call with `--only` rewrote the file with only the gates it had selected, so the first
call's gates were gone. Q824: the rewrite kept "records for gates outside the current selection", and for a `--all` run
every record is inside the selection - so every `--all` run began by writing the file empty and then added to it. The
count in memory stayed whole while the file held only what that run reached after its own start, and a run killed
part-way left a file that could not reproduce the reading it had just printed: 56 records against 109 gates read.

The tree id did not cause either. It was the first thing to suspect, because a record made on a dirty tree is discarded
and that discard is silent unless it prints, and the reading looked exactly like records vanishing. Measured instead of
argued: boardgen and register, the two gates that write generated artifacts, were run against a clean tree and left it
clean, their records carried the clean id, and the tree was 0 dirty before and after. A gate that leaves a diff will be
caught by the id as designed, and its record will not resume, which is the correct behaviour.

Ruled: the rewrite merges. Records read at the start are written back unchanged, a gate that runs again appends a later
record that supersedes the earlier one, and every run prints how many records it carried and how many of the set it
already holds, by number. A run that starts from a short file says so rather than printing a line that looks whole. This
is the same rule as the truncated report and the absence that must name its path, one layer down: the file is a record,
and a record that cannot state how complete it is, is not one.

## 2026-12-12 - no check may read state it did not create in this run

Four times tonight an answer depended on what ran before it, and each was fixed as its own defect before anyone wrote the
rule they are instances of:

- Q821: `test_log` opened a card directory the suite never made. On the development box an earlier run had left it there,
  so the ring opened on someone else's card; on a fresh runner the open failed and every check after it measured that
  failure. One binary, two answers, neither about the product.
- The runner's own kills: a call cut short left a render card under `/tmp` with no process behind it, and the `scratch`
  gate then failed on the runner's mess. The instrument manufactured the inherited state that its own gate correctly
  refused.
- Q824: the resume file was rewritten at the start of every `--all` run with the records *outside* the current selection -
  which for `--all` is none of them - so the file held only what the run added after its own start and a killed run could
  not reproduce the reading it had printed.
- Q828: `ui-copy` and `rostate` read one shared render directory, so a six-gate check after a copy change came back red on
  frames an earlier render had written - "310 frame(s) read, 5 text(s) carrying a source identifier" - while the same
  gates read green against a set rendered in this run, and `rostate` read "5 of 5 boards drawn, 0 refused" on its own
  after reading "every board refused to answer" inside the set.

Ruled: no check may read state it did not create in this run, and no record may be trusted to describe a run it did not
come from. Each run makes the state it asserts about - its own directory, its own card, its own file - and a record says
which run it belongs to or it is not evidence. Where a check cannot make the state itself, it takes the path from the run
that did, and it prints that path when it reports.

This is the same rule as the absence that must name its path and the record that must say how complete it is, seen from
the side of the input rather than the output: a check that cannot say where its evidence came from has not measured
anything, whatever it printed.

## 2026-12-12 - a check proves a thing by what it does, not by how it looks

The status strip's pixel check proved the SIMULATED caption was drawn by counting the accent pixels of the block behind
it. The copy pass made the caption quieter - the words stayed, the accent block became a surface - and the check went red
on a badge that was plainly on the glass, with the message "the badge is not drawn". Nothing was wrong with the frame; the
check was measuring a property the design was free to change for taste, and it did, and the check called it a defect.

Ruled: a check proves a thing by what it does, or by a property the design cannot change for taste. A colour, a fill, an
accent, a font weight, a corner radius - any of those is a style decision, and a check that rests on one will fail the day
somebody makes the thing quieter, prettier or more consistent, and it will fail in the direction that wastes a night: a red
on a correct tree, which teaches the next person to distrust the gate rather than read it. The strip check now counts the
caption's own box in the surface colour, which is the thing the design keeps so the caption has a body; a future change to
that box is a change to what the caption is, and the check is allowed to notice it.

The same rule, from the other side, is why the frame record carries the code a refusal page explained and not only the
sentence it drew: a check on the words can be satisfied by the words, and a check on the decision can only be satisfied by
the decision.

## 2026-12-12 - when a shared path changes, every reader of it is a consumer

The gate runner began handing each check its own output directory per tree in `HB_OUT_DIR`, and the render began
honouring it. Four checks and the render's own drive probe kept a fixed `/tmp/hb-render`, and none of them appeared in
that diff. In CI the result was four red gates that each reported a clean nothing: app-scope "saw nothing", input-paths
counted 0 events, repaint printed "delivered=-1/-1 - the press never reached the input device" and then, from a stale log,
"THE CONTROL HAS DRIFTED - the swallowed press moved the page body" on a page that had not drifted. Every one of those
sentences was true about the path and false about the tree, and one of them was close to being filed as a product finding.

Ruled: a path, directory or environment variable that more than one program reads is an interface, and changing it is not
done when the writer is fixed. Before the change lands, every reader of it is named and read - by search over the tree,
not by waiting for a red to introduce them - and the list goes in the commit message. A red that arrives after such a
change is a consumer nobody listed, not evidence about the product, and it is diagnosed as a path first: the question is
"where did this check look", not "what is wrong with the page", until the first has an answer.

The same rule covers the second half: a check that finds nothing where it looked must say so and fail. A zero it did not
measure, printed as a count, is the shape that let four consumers go unnoticed for a day.

## 2026-12-12 - a saturated value is a wrong reading that looks like a right one

`hb_lock_presence_age_for_test()` moved a stored timestamp into the past so a suite could watch the presence window
lapse without waiting two minutes. The window is 120 s and a suite has been alive for milliseconds, so `now - 121000`
saturated at 1 ms: "lapsed two minutes ago" became "verified just now". The suite that asks for a lapsed presence then
passed alone and failed inside the full set, on the same tree, depending on which clock stub it happened to link
against.

Ruled: a seam, stub or helper that is handed a value it cannot represent must refuse it, not substitute the nearest one
it can. A clamped value is indistinguishable from a correct one at the call site, so it produces a passing test and a
wrong reading - the same failure as a cancelled run read as a completed one, or an annotation read as a log. The presence
seam now records the age it was given, and the two functions that end a real verification clear it.

## 2026-12-12 - provenance outranks a count, and a cap that tracks the debt is not a cap

The citations gate wants every closed row cited in the tree written as closed. There are 71 such rows across 165 sites in
61 files, all of them written before the convention existed. Marking them mechanically takes the finding to zero in one
script run and destroys the blame on all 165 lines, in a repository whose argument is that the audit trail is the
product.

Ruled: the debt is recorded in `docs/AUDIT/closed-cited-baseline.txt` and the past is left alone. The cap is 71 and it is
a ratchet - it may go down, and a change that needs it to go up is a decision recorded here with its reason, never a
number edited in a file. A citation of a closed row that is not on the list fails the gate immediately, so the debt
cannot spread to new rows. The checker prints the debt and the cap on every run, because "no findings" and "the debt is
parked here" must not look the same to a reader.

Two things were fixed rather than grandfathered, because they were not debt: the checker named only the first 200
characters of a finding's sites, so the line a reader was told to fix was sometimes not the line that made the number a
finding; and a hyphen was accepted as a closed marker, so a gate's own description ("Q742 - closed rows cited as live")
was read as a false claim about the ledger.

## 2026-12-12 - an instrument that caps its own output must reserve the line that says what it measured

The host job's failure summary writes at most four failure markers into the ten annotations GitHub keeps per step, taken
in the order they appear in one log. On the run at f1f6720a that meant the annotations carried seven applayer failures
and not the gate set's own line - "FAILED: gates: 116 in the set ... READ 116 of 116 ... 2 UNRUN" - which lived in a
different target's log and described the whole step. The cap did not hide a detail; it hid the reading, and the row it
was needed for (negative-controls-a/-b) stayed open because of it.

Ruled: the line that states what the step measured is emitted first and always, and the per-target reasons fill whatever
is left of the cap - three markers instead of four, one slot reserved. When no such line exists in any wrapped command's
output, that absence is itself announced in the same first annotation, so a run that never reached the line and a run
whose line was dropped cannot look alike.

The general rule, for every instrument in this tree: a limit on how much an instrument may say must never become a limit
on what can be known. A cap reserves space for the line that describes the measurement, or it is a way of hiding the
reading while appearing to report it. Same family as the truncated site list and the four-marker annotation that started
the day.

## D142 - a push is one push: a queued run is dropped when a newer one enters the same group

**What happens.** GitHub keeps one queued run per concurrency group and drops the queued one when a newer run enters the
group. `cancel-in-progress: false` does not prevent it: it stops a *running* job from being cancelled, not a *queued*
one from being replaced. So five pushes in ten minutes leave commits with no run at all, and a commit with no run was
never measured - which is the exact silence `check_verdicts` exists to catch, and why it counts a missing
`device-build` run as a failure rather than a blank.

**Measured on 2026-12-13.** Five commits on main from a burst of pushes carried no `device-build` run at all -
`6ca2fb9a`, `fb6ab5ab`, `754ee6c4`, `54bae04e`, `0c5ab3e1` - while the commits on either side of them did. The host
job was red for it, and the gate was right: the tree was fine and the record was not.

**What to do instead.** One push, then wait for that commit's run to conclude and read its verdict, then the next
push. A batch of commits that belong together goes in one push rather than several. When a push has to be followed
immediately by another - a fix to a red - the second waits for the first's run.

**What not to do.** Do not widen `check_verdicts` to accept a missing run, and do not re-push to "clear" a red it
reports: the missing verdicts age out of the window the checker reads as new commits arrive, and the gate stays as
strict as it is. A gate whose answer can be changed by pushing again is a gate that measures the pushing.

**The consequence, measured 2026-12-14.** Five commits pushed before this rule existed (0c5ab3e1, 54bae04e, 754ee6c4, fb6ab5ab, 6ca2fb9a) carry no `device-build` run, and `verdicts` reads the last twenty commits on main, so it is red at every head until those five leave the window - seventeen more pushes. That red is a debt about the history, not a defect in the head: no head could have been green while they sit there. Q847 carries the design that would end it, and it is not to be touched while the window is dirty.

## D143 - the body belongs to the page for the page's life, not to one build of it

Decided 2026-12-14, on the cardputer reading where the settings page walked twenty rows off a 135 px
glass and the probe's body pointer was NULL at the end of the drive. The page object was being
deleted and rebuilt on every refresh, so the body, the scroll offset, the ring's references and the
harness's pointer all named a thing that was replaced underneath them.

The container is the page; the children are what change. `hb_sheet_page_begin` therefore keeps the
page and the body when the build is for the same page, cleans the body's children, and redraws the
head and the foot. A different page still destroys and builds fresh.

The alternative - keep deleting the body and carry the scroll offset across the delete - was
rejected: it preserves the one number and leaves every other reference dying silently, which is how
this arrived as a "bodyh=2" nobody could explain.

Four guards, each proved rather than assumed:

1. Reuse is explicit. The page is kept only when it is the same page for this build - the parent
   the build was asked for - and never on "some page exists".
2. The clean is provable. After the clean and before anything is redrawn, the body has zero
   children, recorded as a fact for the checks to read, not stated in a comment.
3. The launcher is the risk. It rebuilds on other events too, so it carries its own frames and its
   own drive, and a change it needs is reported before it is made.
4. If A needs more than the lifecycle, stop and report rather than fall back to the offset carry.

## D144 - the chrome budget: no reserved band, a one-line head on short panels

Decided 2026-12-14 from `./render budget` on five panels and the band named at screen_settings.c:416-419.
The measurement: cardputer's page is 121 px, head 34, foot 19, notice band 26, body 2. The 320 px panels:
306, head 34, foot 19, band 48, body 162. The band is reserved whether or not there is anything to say,
and it is taken out of the body after the foot has measured it.

Four rules, settled:

1. **No reserved band.** The notice band is drawn only when there is a notice. With nothing to say the
   body takes the space. A band that exists whether or not it has anything to say is a tax every page
   pays for a feature most pages are not using.
2. **On a panel under 200 px tall the head is one line: the title only, and the breadcrumb is dropped.**
   Not squeezed, not moved into the status strip: the strip already carries three things on a 135 px
   line, the title names the page, and the footer's back control plus one press reaches the launcher,
   which is the whole job a breadcrumb does. A second line of head costs a content row, and a content
   row is worth more than a repeat of where you are. Above 200 px the head keeps both lines - this is
   a short-panel rule, not a global one.
3. **On those panels the notice band, when there is one, is one line** rather than 26 px.
4. **The floor stays.** A panel that still cannot show its banner plus one content row is a chrome
   defect named on that board, not a layout bent around it.

What it should give on cardputer: 121 - 18 head - 19 foot = 84 px of body with nothing to announce,
68 with a one-line notice, from 2 today.

**The rounding (added the same day, after the residual was named).** The 42 px between the body's
bottom edge and the foot on a 320 px panel is the template's rounding at screen_home.c:698-703, not an
object: available 251, body rounded to 2 + 8 x 26 = 210, and the remainder thrown away. The whole-row
rounding stays - a body that ends mid-glyph shows a half row at the fold - and the `- 1` goes. That
rule existed so a person could see there was more below; a ring that reaches the end and a scrollbar
that says so do that job now, and the row it costs is a row a person could have been reading.

The remainder the rounding still throws away is reported in the probe's residual field rather than
hidden: if it is ever more than a row's worth on some panel, the row will say so.

Expected on cardputer: three whole rows where it has none today; the 320 px panels ten where they
have eight.

**Rule 2's scope, and the defect it exposed (ruled 2026-12-14 after the cardputer sweep).** Rule 2
applies to app pages. The lock and the PIN entry are not app pages - they are modal, they have no
back, and they draw their own head - so they keep whatever head they need; that is a scope, not an
exception list. Separately, the lock page's own title was drawing inside the strip's band: with rule 2
in, the sweep read "T11: 'LOCKED' x15-36 y1-7 and 'ENTER PIN' x27-234 y5-15 draw in the same pixels".
That is a defect rule 2 exposed rather than caused - a page drawing over the strip was always wrong -
and it is fixed in its own right: the lock page's content starts below the strip, the strip keeps
saying LOCKED (the state is a different fact from the action), and the proof is the two frames - the
strip still reading LOCKED, the title under it, no text sharing pixels.

**The class to watch on the remaining eleven pages: two things drawing where one belongs.** Three
instances in one day - the terminal's white box over its own transcript, the Wi-Fi page's shell header
where its sheet head belonged, and the lock page drawing its own LOCKED chip and head inside the
status strip's band - all the same shape: a page that predates the chrome it now shares, still drawing
its own copy of it. The fix in each case is the same and it is not a layout nudge: the page starts
where the shell's chrome ends, and the copy it drew goes. When a page is converted, the first question
is what it draws that the shell already draws.

**The fold, ruled 2026-12-14: round whole rows from the top, never clip to a clean edge at the bottom.**
A half row at the fold is the honest signal that there is more below, and the scrollbar agrees with
it. Rounding so the edge lands between rows would make the page look finished at a point where it is
not - the same mistake as the reserved band, and the same as a page printing a count it never got. A
partial row costs nothing and tells the truth.

**The scrollbar check, in the frame rather than in the arithmetic.** After rule 2 the cardputer body
holds three rows of six. The scrollbar must still be drawn, because there is still more below. A third
row that makes the scrollbar disappear on a page that still hides content would be a worse outcome
than the gap it replaced.

**Two consequences to check when it lands.** The band appearing and disappearing changes the body's
height, which feeds the row rounding, which feeds the scroll maximum: a page with a notice and the
same page without one will have different row counts. That is correct, so the probe shows both states
rather than whichever one the fixture builds - one line each. And the one-line head changes what the
head is, not only how tall it is: if the breadcrumb moves into the status strip, the strip carries
something it did not carry, on every page, and the frames of pages that were already green are the
check for that, not only the settings page.

**Rule 2's test.** Moving the breadcrumb into the status strip is a change to a strip every page
shares. If the breadcrumb does not fit there, it is dropped rather than the strip growing taller: a
cardputer frame where the title is whole, the strip still reads what it read before, and the body has
its 84 px is the test, and a breadcrumb lost on a 135 px panel is not a loss.

**The proof is the frame, not the arithmetic.** 84 px of body is a number; a cardputer settings frame
with four rows of content on it is the thing to look at, and it goes with the report.

The probe must then read body height, body y, max scroll and the band after the same settle, so the
row adds up on its face and nobody has to do arithmetic to trust it.

## D145 - a position derived from another component's box reads that edge, never a sum that reconstructs it

Decided 2026-12-14 after six instances in one day of the same shape: two things that must agree about a
number, and only one of them knowing. The terminal's white box, the Wi-Fi page's shell header, the
lock's head inside the status strip, the lock's tries line, the dots crossed by the band's bottom rule,
and - a different half of the class - the reserved notice band and the rounding's `- 1`.

The rule: **a position derived from another component's box reads that component's edge or accessor,
never a sum that reconstructs it.** `band_y + band_h + 4`, not `head_h + 6 + band_h + 4`; the sum has
to keep agreeing with a number defined somewhere else, and it stops agreeing the moment that number
moves - which is exactly what happened when the page moved below the strip.

**The third form of the same sentence, added 2026-12-15: a name reassigned in a loop is not a
location.** Anything reading it after the loop reads the last iteration rather than the thing it
names. Three instances, three files: `head_h` read by the lock's cursor after the opt-out changed what
the head would draw; the band's height and the notice's face; and the sweep's `$OUT`, reassigned per
board, read by the manifest block added later - which wrote a 0-byte manifest and looked correct on its
own. A grep for a name assigned twice in one file finds the shape cheaply: `hold_proof.sh` assigns
`after`, `frame` and `out` twice, `repaint_proof.sh` assigns `QAREEN_ROOT` twice.

This half of the class cannot be seen by a rectangle check: nothing is drawn twice, something is drawn
in the wrong amount of space. The other half - objects drawn in the same pixels - is checked by
generalising T11 from text-against-text to any two drawn rectangles, with exceptions declared as
ownership ("this rect is inside that one") rather than as per-frame skips.

## D146 - the band between the head and the body is a row of the page, and its height is its own

Decided 2026-12-15, after C1's first run found the notice band 2 px outside the content area it belongs to on
the frame that had never been in a sweep (`07-settings-refused`, cardputer): the band was `0,32-239,42` and its
parent `0,34-239,134`.

Three attempts, and the first two are the reason the third is structural rather than a fourth constant.

1. **Reserve the band's own height, placement unchanged** (the page gave up `face + 6` = 13 px while the band drew
   `face + 2 x pad` = 11). Measured: the band went from 2 px outside to **4 px outside**. Reading one of the two
   numbers correctly moved the defect rather than removing it.
2. **Place the band at the top of the container it is inside, and reserve its height.** Cardputer went green and
   t-embed went red: the band landed at y34 and drew over the page title - `T11: 'refused: this device cou
   x4-165 y38-44 and SETTINGS x27-164 y31-41 draw in the same pixels` - because on that board the head sits above
   the content area's top edge. The container was not the page.
3. **The row.** The band is a child of the page host (the body's parent, the box that holds the head and the body),
   the page reserves a row between the head and the body, and that row is taken out of the page's height **before**
   the body is rounded to whole rows.

What that fixes, in one change and with one owner each:

- **Placement** reads the container the band is drawn in - the page host - instead of an anchor computed from the
  body, so the band is inside the box that holds it on both boards.
- **Size** reads the band (`hb_ui_settings_notice_height()`), not a sum that has to keep agreeing with the face and
  the padding the band draws with.
- **The fold** reads the row: the body's height is rounded to whole rows after the row is taken, so the notice state
  no longer ends on 2 px of a 7 px line (the T3 sliver the first notice frame reported). Taking the reserve out of
  the body afterwards could never have done this: the rounding had already happened.
- **D144 rule 1 still holds**: with nothing to say the row is zero and the body takes the space.

The general sentence, which is D145's third form with a fourth instance behind it: **a band whose position is
computed from one component and whose size is computed from another has two owners, and reading either one
correctly does not place it.** The placement has to read the container, the size has to read the band, and the
space between them has to be taken before the layout that rounds it.

Measured after: cardputer and t-embed notice frames both clean (C1 0 violations, no T3, no T11, no T13), the sweep
at 355 frames with 20 failed - all 20 the glyph in its row (Q851's finding), none of them the notice - and
`07-settings.ppm` byte-identical to before the change on both boards (`f1173b23...`, `fefd894a...`), so a page with
no notice is the picture it was.

**The second instance, found the same day by C1's first run (the app box's strip).** The strip was sized from two
line heights (`line_body + line_micro` = 20 px on the dense panels) and then drew an icon whose box is 24, because
`hb_icon` scales to the panel and a 12 px glyph at scale 2 is not 12. The icon sat 1 px above and 2 px below the
strip that owns it, on wifi and gpio on every board - 20 frames. The fix is the same sentence with the content as
the owner: the strip's height is read from its children's boxes after they exist, before the box's division uses
it. Measured after: 355 frames, 0 failed, 0 violations, 0 exceptions, and 16 app frames changed pixels - the strip
growing 4 px is a visible change and the manifest says so rather than the sweep passing quietly.

## D147 - an exception keyed on a role, because a class describes the kit and a frame describes a place

Decided 2026-12-15, after the overlap rule's first run found 3,628 overlaps in 285 of 320 frames and the first
shape it printed was the status strip: `obj 'obj' x8-68 y0-13 and obj 'obj' x3-239 y0-13 draw in the same pixels`.
The strip is built as several cells at the strip's own box, drawn over one another, so "two objects in the same
pixels" is how the strip is constructed rather than a defect on it.

The sentence, and it arrived three times today from three directions: **an exception keyed on a class describes the
widget kit, an exception keyed on a frame describes a place not to look, and only an exception keyed on a declared
role describes the object.** The notice band (D146) and the app box's strip (D146, second instance) were the first
two arrivals: each was a number with two owners, and the fix in each was to name the thing that owns it rather than
to widen a rule.

What a role is, and what it is not:

- **Declared where the object is created**, in the page code (`hb_ui_role(o, "strip-cell")`), and read by the
  record. A role assigned by the checker would be a skip wearing a name.
- **Narrow by construction.** Each role names the parent kind it is legal under (`ROLES` in check_layout.py:
  `strip-cell` is legal under an `obj`). An object wearing a role under the wrong parent is a finding of its own
  (C3), so a role cannot be attached to anything anywhere.
- **Read in the exception file with `@`**: `obj | @strip-cell | why` reads "an object with this role, under this
  kind of parent, is where it belongs". It answers both rectangle rules - containment and overlap - because it is
  one ownership fact.

Measured on the day it landed: 3,628 overlaps before the vocabulary, 2,723 after, with 905 excused by one line and
1,145 objects carrying the role. The remainder is two shapes - a box and its label drawn as siblings (454) and two
page-sized layers drawn as siblings (437) - which is the same construction habit: the tree stacks surfaces as
siblings instead of nesting them. That is not noise and it is not a missing role; it is a question for the owner,
because a "surface" role broad enough to excuse it would excuse almost any pair of rectangles, and nesting the
pages is a layout change across every screen.

## D148 - an instrument that reports nothing has not reported zero

Decided 2026-12-15, the third instrument defect of the week and the second that lied by reporting nothing.

- **The record's rect emission** (c7e14894) emitted no container for months of frames: its `else` bound to the
  inner "this label has text" test, so 24 entries carrying `o` across 315 frames were all empty labels, and every
  panel, band, dot and rule was thrown away. The sweep was green because no rule read them yet.
- **The sweep's parse of the containment line** read `0 exception(s) applied` while the checker applied 905,
  because the line grew a fourth number (the objects carrying a role) and the pattern was anchored to the end of
  the line.

The rule, in one sentence: **a count that is produced by parsing is an instrument, and an instrument that cannot
see its number must say so rather than print the number that means nothing to do.** Both of these printed a zero
that a reader would take as a clean result. The containment line's own guard already refuses to report zero objects
- that guard is why the first defect could not pass as a pass once the rule existed; the second was caught because
the two numbers disagreed in the same line, and it will be caught earlier next time by the same rule: when a parse
produces nothing, the sweep says the parse failed rather than printing zero.

## D149 - one container, not two: the page host is the page

Decided 2026-12-15 (64f86e0a). Four sites cite this decision in the code - `hb_ui.c:180` and `:2015`,
`app_wifi.c:773`, `app_subghz.c:461` - and the entry was not in this file: the number was cited from the day the
change landed and nothing here said what it decided. It is written here from the commit that made the change and
from those four comments, and it is placed in its number's place rather than at the end, so the ledger reads in
order.

The record said it plainly: a page container inside `s_content` holding nothing, and the page host as a sibling on
the screen holding the head and the body. Two containers, one of them empty, and the 21 px between them is what
every page had been paying for - the notice band's three failed attempts, the glyph and the fold all sat in that gap.

`s_content` is the page host now: it starts at the strip's own drawn height (`HB_STRIP_H`, 13) instead of
`page_budget().status` (34), and a page is created as its child at 0,0 rather than as a sibling on the screen. The
strip's height is the truth because it is the only one of the two numbers that is drawn.

Measured at the change: t-embed 07-settings has its three containers at 14 instead of 34, 34 and 14, and the frame
is byte-identical (f1173b236fda before and after); cardputer app-wifi moved its content up 20 px, which is the band
it had been paying to a container that held nothing; no page lost a row (check_short reported the same 17 frames on
the cardputer and 0 on the other boards, and no T3 sliver appeared); the overlap count fell from 2,723 to 1,960 with
the same 905 exceptions, so 763 of the remaining overlaps were the template stacking its two halves. What was left is
per-page work: 323 object/object and 300 object/label pairs, each page done when its own violations are gone.

## D150 - a render proves what the host actually ran

The renderer links `host/render/stubs.c` for `hb_task_start`. That implementation calls the worker inline before
returning. The host RTOS pump is for tests that link the production task implementation, not the renderer. An
allowed Wi-Fi action calls the host scan stub; only then can the host HAL return its six synthetic entries. The
frame proves a gated UI action and a list populated by the host fixture. It proves neither six RF observations
nor asynchronous timing, cancellation, or scheduling on a board. Do not add a pump to explain this frame.

Keep `render-crypto` as the sweep default: image verification works against a signed host fixture, while plain
render has no verifier and both are host executables, not flash images. Each frame records the trust-store state
and the observed boot verdict separately. A trusted key does not imply a verified image. Recovery fixture frames
also identify the recovery case they draw without claiming that it was the actual boot verdict.

Use the sweep's counted image paths as its manifest inventory. The previous manifest omitted 35 of 355 frames:
seven probes per board on five boards were written outside its root, some to paths reused by the next board.
Compare matching paths and report additions and removals separately. A complete set can still contain failed
layout checks; missing or duplicate frames cannot replace the comparison baseline.

## D151 - the badge says the state, the line says what would change it

A page that shows both a state badge in its header and an axes line under it is saying one thing twice. Recon does
it today: "UNPROVEN" in the title row and "NOTHING SEEN / NOT CONFIRMED" beneath it. Two words for one fact teach a
person to read neither, and deleting one of them loses a fact the other does not carry.

So they divide the work. The badge names the state the page is in, in the vocabulary the rest of the tree already
uses for it. The line names what would make that state stop being true - the evidence, the act, or the person's
decision that would move the page on. Where the page cannot know what would change it, the line says that, in the
page's own words; an honest "this page cannot tell you what would prove it" is a better line than a second copy of
the badge.

Apply it page by page, during that page's conversion, with the frame that shows the two reading differently. Not as
one rewrite of the shared axes line: that line is drawn for every page, and a single commit to it moves a hundred
frames at once with nobody having looked at them - the shape of change this tree has paid for before.

## D152 - the driver gate takes a lease, and the two consoles hold different command sets

The owner decided on 10 December that the radio takes a hardware handle before any radio command opens, "because a
code check can be stepped over and a handle cannot". Q407 made the handle real for `hb_hal_radio_release()` and left
the driver path where it was: `hb_hal_radio_wifi_start()` and `_stop()` decided by comparing the live slot's owner
string with the string they were handed, so any caller that spelled the holder's name drove the radio stack while
holding nothing. On 19 December he named that as the bypass his decision was meant to close.

So `wifi_start` and `wifi_stop` take a `const hb_lease_t *` and check it the way release does - the slot is live, the
generation matches, the tag matches. The owner string stays for the log line, read from the slot the lease names
rather than from the caller's word. Two console actions reach the radio with no lease on purpose: `radio kill` is the
safety direction, and a kill that needed the consent of the thing it kills is not a kill switch; `radio rearm` grants
nothing and drives no driver call, so a lease for it would be a lease the arbiter never granted to a holder. Both are
recorded in `hb_console.c` beside the actions, so the exception is a decision a reader can find.

The gate also moved out of the device-only block. It used to sit inside `#ifndef HB_HOST_BUILD`, which is why the one
rule in the arbiter that was wrong was also the one rule no host suite could reach. The three driver calls now go
through one seam that succeeds and counts on the host, and `host/tests/test_radio_wifi_gate.c` holds the gate: the case
he named (the holder's name and no lease is refused) plus a spent, a forged and a superseded lease, and the same for
stop. It fails four cases on the pre-fix gate and passes on this one.

**The six and the seven are not the same list.** On 14 December he approved "the first six commands, all six" from the
terminal design. Those six are console words, read line by line in `hb_console.c`: `verify`, `head`, `claims`,
`manifest`, `lock`, `perm revoke-all` - the commands that only read or only take authority away. The terminal page
registers seven words of its own (`app_terminal.c:156`): `help`, `status`, `apps`, `hw`, `radio`, `scope`, `logs`.
That table is older than the design - it is in the tree's first commit - and it is a different dispatcher: five of its
seven (`help`, `status`, `apps`, `hw`, `logs`) are not console words at all, and the two that are (`radio`, `scope`)
are console words the design held out of the first set: `radio` until the handle exists, and `scope` on hold because it
moves where the radios may operate, which is the legal boundary rather than a screen. So none of the seven is one of his six, and no count of the seven answers the six: the design
governs the console, the page's list governs the page, and a future command registry has to replace both rather than
extend either.

## D153 - a red that everybody agrees is somebody else's becomes permanent by agreement

Two suites were red in this tree for weeks and every reading of the tree was correct about
them. test_store_proofs read 40 checks and 2 failures: a fresh device could not record its
first trust record, so it could not trust a key at all. test_trust read 68 passed and 1
failed: "a key of real length is accepted at first use", because the proof of a string write
read the value back into 128 bytes and reported a store that kept nothing while the store had
it whole. Both were real defects in the product. Both shipped.

Neither was hidden. Each was measured, each was named in a report, and each was attributed to
a different cause by the person reading it - the fixture, the stub, somebody else's change -
and the attribution was never re-tested. That is what made them permanent: a red nobody owns
stays red while every agent that looks at it concludes, correctly and briefly, that it is not
theirs.

Two things about where they lived, and the second is the rule:
- They were in `suites`, one of the six gates that a reading of "120 of 126" never reached. A
  reading that cannot cover the whole set should say so, and the gates it does cover first
  should be the ones that run tests, because a reading that misses those is a reading of the
  paperwork.
- A baseline entry with an untested reason is worse than no baseline, because it says "this is
  handled" in a voice nobody questions. Five entries were tried at HEAD: three reasons were
  false and their checkers joined the set, one described a state the checker never reported,
  and one carried a number that had been wrong for long enough to teach a reader not to trust
  the file.

The rule: a red is owned by whoever reads it. "Not this change" is a measurement, not a
conclusion - it says the change did not cause it, and says nothing about whether it is a
defect. Before a red is left standing, the person who saw it says what it is: a defect with a
row, a decision with a row, or a fixture that cannot reach the state it asserts, with the
evidence for that third answer. A red left unattributed is a red that will still be there
next month, and by then everyone will agree it is somebody else's.

## D154 - the checks before a commit are the checks CI runs, in CI's form, on the tree about to be pushed

Written on 2026-12-25, after the third time in one day that a commit passed every check run before it and went red on
CI: the callers gate, then the register gate, then the device build, each caught by a check nobody had run. The list
that failed was "the three build targets", and the lesson is not that the list needed a fourth entry. A list of
targets that grows every time CI teaches us a new one is always one behind, because the thing that runs on the push is
the whole set, not the part someone remembered. The three targets were a proxy for the host set and the device build;
the proxy is what failed, not the effort behind it.

So: before a commit, run what CI will run, in the form CI runs it, on the tree that is about to be pushed. That is
`python3 host/tools/gates/run.py --all` for the host set - not the two or three gates that happen to touch the change -
and the device build (`gen_build.py` into a configured build directory, then `idf.py build`) whenever the change
reaches a device source. A change that cannot run a check locally says which check it could not run and why, in the
commit message, rather than reporting green over it. The cost is minutes; the alternative is a red main that teaches
the next session the same lesson, which is what this row exists to stop.

## D155 - one push per device-changing commit

2026-12-27. A run is created by a push, one per push, for the commit the push lands on. A push that carries
three commits therefore judges one of them, and the two under it are judged by nothing - however the
concurrency group is set, because no run is ever created for them.

The instance that made this a decision: 37659333 changes `app_mission.c`, `hb_apps_ui.c` and the render
stubs. It went up in the same push as 508fdecb and d788ce05 to save a round trip. d788ce05 got the run;
37659333 has no check-run at all, and covered_by_later() cannot cover it because d788ce05 changes
`app_mission.c` again, so its device paths are not identical between the two. `check_verdicts` said so on
main in its own words - `a commit with no verdict is not a commit that passed` - and was right.

D154 says the checks before a commit are the checks CI runs, on the tree about to be pushed. This is the
same sentence for pushes rather than commits: the unit CI judges is a push's head, so the unit that carries
a device change is one push. A push may carry docs, register and manifest commits behind a device commit;
it may not carry two device-changing commits, because the first will never be read.

**Made mechanical (2026-12-28).** The rule above was a resolution to remember, and I broke it twice in two days -
9a68a95d and 9730f51c went up in one push with their successors, and the dispatcher repaired them after the gate had
already gone red on main. A rule that depends on remembering is the same class as a check that depends on someone
running it. So `.githooks/pre-push` refuses a push carrying more than one device-changing commit, names the commits
it found and says how to push them one at a time; its classification is `check_verdicts.py --push-check`, which uses
the gate's own `needs_run()`, so the hook cannot drift from the gate. Install it once per clone:
`git config core.hooksPath .githooks`.

The repair is mechanical and now automatic (`.github/ci/dispatch_missing.py`): after the set, CI reads the
`check_verdicts: missing <sha>` lines from the gate's own failing run and dispatches a gates run on each one
that has no run of its own, bounded and idempotent. It read a `--list-missing` flag until 2026-12-29, when
the flag and the failing run gave different answers on the same push - the gate named 7e7861c7 and the
dispatcher said there was nothing to dispatch - so the flag is gone and there is one list, printed by the
check that fails. That closes the hole for what has already
landed. It does not make the rule unnecessary: a dispatched run costs a full set and a round trip, and the
rule costs one push.

## 2026-12-29: a launch needs authorising because it acts, not because of its category

The launch path wrote an authorisation record before starting an app whose category was OFFENSIVE. That category is
gone - the two apps that carried it call no radio and no network, one installs the scope token and the other checks a
target against it - so the record now keys on the app's own flags: `needs_scope` or `needs_confirm`.

What changes in the record: **Missions writes no launch row.** It requires neither flag, because it is the page that
installs the token and cannot require what it issues. Its own act - the token install - is still recorded, by the gate,
as the effect it is. Everything that names a target or needs arming still writes its row before it starts, and that is
now the rule the code states rather than a category it inferred.

Why here rather than in the commit message: this changes what a case file contains, and a reader of the record needs to
know why one launch is missing from it. A commit message is read once.

## 2026-12-29: a capture leaving the card is its own effect, not a card write

The transfer page recorded every upload and no download. `POST /put` asks the gate for `HB_EFFECT_CARD_WRITE` with the
management token and writes an outcome record with the digest of what landed; `GET /get` checked the token, the transfer
switch and the name, then streamed the capture and wrote nothing. A token holder could take every capture on the card
and the chain would not say a file had left.

The fix adds `HB_EFFECT_CARD_READ` rather than reusing `CARD_WRITE`. A record that says a write happened when a capture
left the card is the defect this pass keeps finding: the record reporting on something other than what it measured. The
read's authority is the management token alone - the credential the upload presents - because no presence path exists for
a download from another machine, and a row of `HB_AUTH_NONE` would have made the read a class the register refuses.

What the chain holds now: the gate's decision, and an outcome record under `web:capture` naming the file, the bytes that
left and whether the client took the whole file. A client that goes away mid-file records `proved=false` rather than
claiming the capture left when half of it did. The listings - `/`, `/status`, `/files` - are not covered by this: they
enumerate rather than hand over a capture, and if they are to be recorded they get their own row rather than widening
this one.

## 2026-12-29: the listings are split by what they disclose, not by symmetry

The file server's three listings were unrecorded together. They are not one thing. `GET /files` returns the inventory of
captures - every name on the card - and knowing what exists is the step before taking it, so it goes through the gate as
`HB_EFFECT_CARD_LIST`, its own class beside `CARD_READ`, with the management token as its authority.

`GET /` and `GET /status` do not go through the gate, and the reason is written down rather than left to symmetry: `/` is
a fixed page naming the endpoints and the header a client sends, and `/status` is device state - board, versions, uptime,
heap low, the register's claim counts, the transfer flag. Neither carries a capture name or a count of captures anywhere in
its body. Gating them would put a record in the chain for reading a page that discloses nothing about the card, and a
record that cannot say what it protected is the same defect as a record that says the wrong act happened.

What would change that: if either body ever grows a capture name or a count of them, it belongs in `CARD_LIST` the day it
does, and this paragraph is the reason a reviewer should ask.

## 2026-12-29: the device build goes last, because it stamps the frames

**Rule.** A device build rewrites `build/esp-idf/qareen/gen/hb_build.h`, and that header carries the commit the render
binary stamps into every frame's layout record. So any frame rendered after a device build is stamped with the tree that
build ran on, and a set that follows a device build on a newer commit reads frames from the older one: `frames`, `ui-copy`
and `refusal-reason` fail together with `rendered from <older>, offered for <tip> or <parent>`.

**Order.** Set first, device build after it. If the header has already been rewritten - or the commit moved after a build -
the repair is `python3 host/tests/gen_build.py --out build/esp-idf/qareen/gen` at the commit under test, then the render
binaries rebuilt (`make -s render render-asan render-crypto`), then the sweep. Clearing the render or sweep directories
does not help: the stale commit is in the header the binary compiles, not in the directory.

**Why it is a rule and not a note.** It cost two sets in one day, and both times the failure read like a copy defect - one
frame record naming a commit two back - rather than like a build-order problem. A note in a report would be read once; a
rule is what the next run of the set consults.

## 2026-12-31: a green from an artifact the sweep did not build is not a green

**Rule.** A gate may only read what it built. The mynet populated frame is rendered with a token minted by
`host/tests/hb-token-mint`, which is gitignored, and the `sweep` target did not build it. On a clean checkout the mint
call failed, the token path did not exist, the install logged `scope: token file not found`, the page drew a refusal
where the frame is about the answer, and the render exited 6 on the line it logged. The set was green here and red in
CI on the same commit, because an earlier `applayer` run had left the binary in the tree.

**Fix.** `sweep` depends on `token-mint`. The case that proves it: delete `host/tests/hb-token-mint` and run
`make sweep` - before, the mynet frames fail; after, the sweep builds the mint it runs and all 600 frames pass.

**Why it is a rule.** The same class as the device-build ordering lesson above: the instrument had state of its own, and
the state was the thing it measured. Any gate that reads a gitignored binary, a scratch directory, a cache or a
generated header carries this debt until its target builds it. A local green is worth nothing until the same tree has
been read with the artifact removed.

## 2026-12-31: a gate that counts harnesses has not run a proof

**Rule.** The local `cbmc` gate ran `check_cbmc.py`, which counts harnesses and asserts that each step declares its
bound, and never ran a proof. The proofs lived only in CI's own job. A5 added an effect that needs a target and the
authority proof's A3 assertion went red on the runner - `[main.assertion.6] line 65 A3 an accepted authority on an
unrefused effect allows: FAILURE` - while the local set read `cbmc green` on the same tree.

**Fix.** The gate runs `host/tests/cbmc/run.sh` as well, through `host/render/cbmc_proofs.sh`, and exits 2 with the
reason when there is no `cbmc` on PATH, which the set reads as UNRUN and not as a pass. The wrapper sits beside the gate
rather than in `host/tests` because `check_gate_coverage` reads a gate's script from `host/render`; wrapping the checker
in a script the coverage gate cannot see made `check_cbmc.py` "in no gate and not in the baseline", which is that
checker doing its job.

**Why it is a rule.** A checker that verifies the shape of an instrument is not the instrument. The set now reads what CI
reads, and the two reds that prompted this - one proof, one artifact - were both invisible to a local set that had been
trusted.

## 2027-01-01: a run that ends with work open sets its own wake before it ends

**Rule.** Every run that ends with work still open creates the wake that starts the next step, in the same run, before
it ends. Naming the next assignment in the report is not enough: a report is read by a person, and a person noticing a
silence is not a mechanism. The wake is.

**What it cost.** A6 was finished and pushed on 2026-12-31 at 16:50, with its two remaining frames named in the report
and in the study. No wake was set. Nothing ran for a day: the next commit on main came after a question asked on
2027-01-01 at 21:55, and the day's work was the question rather than the frames. The work was not lost, which is the
only reason this is a rule and not a row; the day was.

**Why mechanical.** The old rule - say the next assignment in the report - depends on the reader. This one depends on
the run: `tools wake_schedule create` with the tree, the resume file if a set was interrupted, and the next step, in
the same turn as the report. A run that ends with nothing open sets nothing; a run that ends with anything open always
leaves a wake behind it, so the silence this cost a day cannot happen quietly.

## 2027-01-02: a rule enforced by a mechanism that never runs is not a rule

**Rule.** D155 - one push per device-changing commit - was enforced by `.githooks/pre-push`, which calls
`check_verdicts.py --push-check`, whose selftest plants a `.c` path and a `.md` path and asserts the answer flips. The
hook was correct and its selftest passed. It could not fire: this environment sets `core.hooksPath` to `/dev/null`,
which `docs/GATES.md` records, and the push goes out as a raw `git push`, which does not consult a hook at all. The
rule was a note to whoever remembered it, and on 2027-01-01 nobody did.

**What it cost.** `f7a5193b` (committed 20:54 UTC) and `e311f670` (21:36) reached main in one push at 21:54:44. A push
creates one run, for its head, so `f7a5193b` - a device commit, six files - was judged by nothing. At 22:05 the
verdicts gate failed the run on `e311f670` with its own line: a commit with no verdict is not a commit that passed.
The dispatcher repaired it from inside CI at 22:13:56, and that run's `device-build` concluded success at 22:18. The
local set could not see any of it: without `GITHUB_TOKEN` the gate exits 2 and the set records UNRUN, so the tree read
146 green and 0 failed here while the runner read 146 green and 1 failed on the same 151 gates.

**Fix.** The check moved onto the door that opens. `host/tests/push.sh` reads the remote's main with `git ls-remote`
and runs `check_verdicts.py --push-check <remote_main> <head>` before it pushes, refusing a range that carries more
than one device-changing commit and naming the commits. A `ls-remote` that comes back empty refuses too: a range that
cannot be classified is not a range that passed. The cases that prove it, both directions: `--push-check 3d812c10
e311f670` refuses and names `f7a5193b` and `e311f670`, the two commits from the incident; `--push-check e311f670
61520ba8` passes and pushes. The hook stays for clones that honour it, and the script is now the same check rather
than a second opinion.

**Why it is a rule.** The same family as the two entries above, one step earlier. There a gate read an artifact it had
not built, and a gate counted harnesses instead of running a proof: both were instruments that could not fail. This was
an instrument that could not run, which reads green in a review of the tree and enforces nothing. A mechanism earns its
place on the path a person actually takes - here `bash host/tests/push.sh` - and anything installed beside that path is
a note until someone proves it fires.

## 2027-01-02: before writing a check, read the list of checks

**Rule.** A gate list is the tree's own account of what it already proves. It is the first thing to read before writing a
new checker, and the last thing anyone reads if they start from the source. Every entry above is about an instrument
that lied about the tree; this one is about an instrument that was already there.

**What it cost.** Two hours of a run, and a commit that was thrown away rather than reverted in public. The finding -
"a permanent credential travels in a URL" - was read out of item 16's text, `hb_web.c` was read to see what the tree did
today, and `check_web_token.py` was written, proved green over the five handlers and red on a planted query-string
fallback, committed as `cfca1a70` and given to the door. The door's own run then printed two gates that had been in the
set all along: `web-tokens` (`check_web_tokens.py`: every handler calls `token_ok(r)` before it touches the request, and
an empty expected token never matches) and `web-token-transport` (`check_web_token_transport.py`: no query-string read of
the token and no token placeholder in a served page). Together they covered the new checker exactly. A third checker for
one fact is the same defect as two lists for one set - it is a second owner of one rule, and the day they disagree nobody
can say which one is right.

**Fix.** The door was killed before it pushed, the tree reset to `0f9e1b5d`, and the commit discarded; the checker
survives outside the tree at `/tmp/check_web_token.py`. The work that remains for item 16 is the browser half only,
because the URL half was already enforced twice.

**Why it is a rule.** The tree says what it proves in one place - `GATES :=` in `host/render/Makefile` - and that list is
cheaper to read than a checker is to write. Reading the source tells you what the code does; reading the gate list tells
you what the build will not let the code do, which is the question a new check exists to answer.

## 2027-01-02: the set cannot fail on a file it does not compile

**Rule.** A host suite green over a source says nothing about whether that source builds for the device. Device-only
sources are compiled by the device build and by nothing else, so the device build is not a formality at the end of the
door - it is the only gate that reads them at all.

**What it cost.** Two catches in one commit, both on files the 104-suite host set had already passed. The first: a
missing include in a branch only the device compiles. The second: `esp_random` called with `esp_system.h` included, where
the declaration lives in `esp_random.h` - the host build had its own stub, so the host set compiled a call the device
toolchain would reject. Neither was visible to any host gate, and the set read green on both.

**Fix.** Nothing in the gates; the lesson is about what they can reach. The device build stays the last step of the door
and its failure is a refusal, not a warning, because a set that reads 149 green on a tree the device cannot compile is
the artifact lesson one layer down: an earlier entry here is a gate reading an artifact it had not built, and this is a
set reading a file it does not build. The habit that follows: after touching a device-only source, run the device build
first and the host set second, not the other way round.

**Why it is a rule.** The same failure shape as the entries above, and the one that is easiest to talk yourself out of -
the set was green, the suites ran, the number was real. A number that names its population is honest only if the
population is the one the claim needs. "104 suites, 0 failed" is true and does not say the firmware compiles.
