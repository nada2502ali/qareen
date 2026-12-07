# Step 4: critical review of the plan

Reviewed against the plan in `docs/PLAN.md` before writing code. Each finding: what breaks, why
it matters, what to do. Severity is about damage if shipped as planned.

---

**R1 (high) - LVGL will eat the internal RAM and starve the radio stacks.**
`LV_MEM_CUSTOM` with plain `malloc()` on ESP-IDF allocates from internal SRAM first. A few
hundred widgets plus five font sizes plus two draw buffers is easily 200 KB, and Wi-Fi plus
NimBLE need their own internal buffers. Symptom would be a board that boots, draws, and then
fails to scan with an unhelpful error.
Fix: a dedicated LVGL pool in PSRAM, draw buffers in PSRAM, internal-RAM figure logged at boot,
and a stated budget enforced by that log.

**R2 (high) - "Mutex-protected snapshot" is hand-waving, and the UI will hold dangling pointers.**
If a worker writes strings into a struct the UI reads by pointer, the UI can render freed memory
between ticks. That is a crash in the launcher, the worst place for one.
Fix: snapshots are fixed-size, self-contained structs (no pointers), copied under a mutex with a
sequence counter. No LVGL call from any task but the UI task; assert that in debug builds.

**R3 (high) - Promiscuous monitoring and station scanning fight over one radio.**
`esp_wifi_set_promiscuous(true)` while associated drops the link; scanning while monitoring
returns nothing useful. The plan said "one radio mode at a time, shown in the UI" but gave no
mechanism, so two apps would each believe they own the radio.
Fix: a radio mode lease in the HAL (`IDLE`/`SCAN`/`MONITOR`), granted to one owner at a time,
with the holder id shown in the status bar. A second requester gets `HB_ERR_BUSY`, not a
half-working radio.

**R4 (high) - Board detection by I2C address is not identification.**
Address 0x76 is a BME280 *or* a BMP280; 0x24 can be a PN532 *or* something else. Labelling a
BMP280 as a BME280 means the Sensors screen offers humidity that does not exist.
Fix: per-device identification procedures, and an explicit `unknown device at 0xNN` state. For
the PN532 that means the GetFirmwareVersion command and its ACK frame, not an address match.

**R5 (medium-high) - `hb_hal_wifi_present()` always returns true, which is a claim, not a check.**
On a board with no antenna, or with the radio disabled, that is the firmware lying in the one
place the specification forbids it.
Fix: capability, not presence: `UNAVAILABLE` / `READY` / `BUSY`, and the UI prints the state it
actually has.

**R6 (medium) - OTA is described as if a server exists. It does not.**
`esp_https_ota` needs a URL and a TLS trust anchor; we have neither. Claiming "OTA works" would
be exactly the kind of plausible-but-wrong status this project is supposed to avoid.
Fix: phase 1 implements the mechanics that can be verified (two slots, mark-valid, rollback,
version reporting) plus update from `/storage/firmware.bin`, and the HTTPS path is documented as
requiring an operator-supplied URL and certificate.

**R7 (medium) - "Signed-by-hash image" is not a signature.**
A SHA-256 check proves the download matches the hash you were given, nothing about who built it.
Fix: drop the word signed, or implement real signature verification. Phase 1 says "hash-checked"
and reserves "signed" for when secure boot is enabled.

**R8 (high) - `/storage/cases` with nothing writing to it is a fake affordance.**
An empty evidence directory in a security product implies evidence capture that does not exist.
Fix: implement the minimal real thing now - write artifact, SHA-256, JSON manifest with source
app, assessment id, time and sync state, append-only index - or remove the directory. Decision:
implement it, because the offensive and defensive apps both produce artifacts.

**R9 (medium) - One CIDR per assessment is not a scope, it is a target.**
Real work is several ranges.
Fix: up to four ranges per assessment, all checked on every gate call.

**R10 (medium) - No time source, so expiry and evidence timestamps are untrustworthy offline.**
The S3 has no RTC.
Fix: SNTP on Wi-Fi connect, monotonic clock for scope expiry (already correct), and every
evidence manifest records whether wall time was synced.

**R11 (medium) - The terminal is a permission bypass unless commands are gated too.**
Giving the shell `SYS_ADMIN` means the shell can do anything, which makes per-app permissions
decorative.
Fix: the shell dispatches registered commands, each declaring the permission it needs, checked
per command and logged with its result.

**R12 (medium) - The host renderer can show states the device cannot reach.**
If the harness stubs permissions as "granted" and hardware as "present", the renders become
marketing rather than verification.
Fix: compile the real gate code on the host where it can run, and caption any stubbed value in
the render itself.

**R13 (medium) - "Zero warnings" is not achievable if our flags hit vendored LVGL.**
Fix: warning flags apply to `main/` only; the LVGL component keeps its own flags. State the rule
so the milestone stays honest.

**R14 (medium) - A blocking Wi-Fi scan can trip the task watchdog.**
`esp_wifi_scan_start(blocking)` parks the calling task for up to ten seconds.
Fix: non-blocking scan plus an event group with a timeout, worker subscribed to the watchdog
with a generous budget, and a cancel path that actually returns.

**R15 (medium) - Per-line log writes to FAT will wear the flash and stutter the UI.**
Fix: 2 KB buffer, flush every 2 s or 32 lines, rotate at 256 KB, and never write from a radio
callback.

**R16 (medium) - The RAM gauge will be wrong.**
`heap_caps_get_free_size(MALLOC_CAP_8BIT)` includes PSRAM, so the number shown would be an
8 MB pool and look healthy while internal RAM is nearly gone.
Fix: report internal and PSRAM separately; the gauge shows internal.

**R17 (medium) - Crash accounting without a policy is a counter nobody acts on.**
Fix: restart once, then mark `FAILED` and raise a notification. Never silently restart an app
that was capturing.

**R18 (low) - Reduced motion is in the settings list but not wired.**
Fix: config flag read by the page transition, plus a render that proves it.

**R19 (high) - The repository route was unresolved.**
Web upload flattens directories, which a firmware tree cannot survive.
Fix: repo-scoped SSH deploy key with write access to that one repo, documented with its
fingerprint and the exact removal steps.

**R20 (medium) - The plan never states a licence for our own code.**
Fix: MIT for our code, no AGPL text anywhere, and a NOTICE entry for anything borrowed from an
MIT project.

**R21 (medium) - "Ten working applications" is a promise the hardware cannot verify.**
Several will be status screens on a bare board.
Fix: `PHASES.md` defines per app what it does with no module, and what it adds when a module is
present. "Working" means both branches are implemented and honest.

**R22 (medium) - No CI or repeatable check.**
Fix: `tools/check.sh` runs the build, the host tests and the renderer, and its output is what
gets reported.

---

## Verdict

The plan survives with corrections. Nothing in it is unsafe to build; three things in it were
dishonest as written (R6, R7, R8) and are corrected in `docs/DECISIONS.md`. Two things were
architectural hand-waving that would have cost a rewrite (R1, R2), and one was a real radio bug
waiting to happen (R3).
