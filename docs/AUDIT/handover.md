---
id: audit-handover
type: audit
aliases: [handover, phase1-handover]
---
# Handover: the tree as it stands

This is the state of the tree on `main` at the commit that carries this line, written for the audit pass and updated with every fix pass (the archive the auditor read was `e1e65e9`): what is here, what each file is for, what the boards are, and where the weak points are. It describes the code, not the plan; the plan is `docs/PLAN/`.

**When an agent stops.** An agent that ends its turn with work still open in front of it says in its last
message either what the next assignment is or that it has none. It does not end on a hold and leave the
queue to be discovered by a nightly count: on 2026-12-20 the fixer stopped correctly at the end of the audit
and nothing was assigned after it, so two half-done items sat untouched for four days while the queue's own
record was the only thing that knew.

**The batch of 2026-12-23** is written up in `docs/AUDIT/batch-2026-12-23.md`: the first end-to-end read of the
149-gate set, the ten gates that could not pass, what each was actually reading, and the guards that replaced
them. Read it before touching a checker.

**Read this first:** nothing in this tree has run on hardware. Every claim below is compile-verified or render-verified, and the two are labelled. Where a fact can only come from a board, it is listed under *Fragile places* as unverified rather than stated.

## Next wave, first item: the six permission-store stub rows

check_stubs' allowlist carries six rows for `hb_perm_*` stubs in `test_case_begin.c` and `test_console_gate.c`, and
those are the stubs that made N1 invisible: a suite that fakes the permission store cannot see a gate that asks for the
token before it asks whether the capability is granted. They were kept in wave two with their reasons, and the reasons
are mechanical, so this is a build change rather than a design one:

1. `hb_perm.c` needs `hb_config_get_i32`, `hb_config_set_i32_proven` and `hb_event_publish_simple`.
2. `host/tests/stub_config_ram.c` defines the first and not the proven setter - the setter that writes and reads back,
   which is the property the store depends on (Q734/Q188).
3. Neither suite defines an event publisher, and `test_case_begin.c` stubs five `hb_perm` symbols
   (`hb_perm_granted`, `hb_perm_from_name`, `hb_perm_name`, `hb_perm_grant`, `hb_perm_revoke_all`), so linking the real
   store means re-pointing its grant path at `hb_perm_grant()` and changing what the suite asserts.

The order that follows from that: add the proven setter to the config stub, add one event stub per suite, link
`hb_perm.c` and drop the five stubs, then grant through the real door in the cases that need a capability. A suite that
cannot take the real store after that says which symbol stopped it, in its own row.

## What the last session found, in one place

Two pages were wrong in the 2026-12-11 session and seven instruments were. The pages were Q779 (the boot screen's
status line and the line under it drawn in the same pixels on every board) and Q781 (the recovery page's action line cut
on the 240x135 panel); both were things a person would have seen on the glass. The instruments were Q780 (the mission
expectation that did not know which trust state it was asserting), Q782 (the scrollbar threshold set above the smallest
real overflow), Q783 (a one-pixel clip counted as a half-drawn line), Q784 (a page that scrolls on one board and was
missing from `scroll_pages.txt`), Q786 (two checks measuring a board against another board's store), Q787 (a no-key pass
pointed at a store directory that did not exist) and Q788 (a frame count over two populations). Every one of the seven
would have shipped a red that meant nothing or a green that meant nothing. The rule they produced is Q789: no check may
keep its own copy of a fact another thing owns - not the page's words, not the device's input, not the board's manifest;
it asks the owner, or it names the row that stops it. The same session closed Q776, where one wrong accessor had five
consequences: the back control it handed out was an object the focus cycle did not hold, LVGL ignored focusing it, a
remembered flag said it was in the cycle, and two product callers were misled by the same answer.

One more instrument failed in that session, and it failed in the register itself (Q798). The close path wrote its three
files one at a time, so a script that asserted on its second row left a number out of the open register with no new
close naming it, and the commit message said both rows were closed. check_register printed the citation gap and the
unmarked close; the report read only its last line and called it green. Two rules came out of it, and both are enforced
rather than written down: a commit message may not claim a state the tree does not have, and the claim is checked
against the files (`check_register.py` rule 4, which reads the last commit's message and refuses a row it says was filed
or closed that the ledger does not hold); and a close lands in all three files or in none of them
(`docs/AUDIT/close_row.py`, whose selftest refuses a partial write and is run by rule 5 of the same check). A close is not finished by that script alone: it removes the row and writes the close, and the counts a
reader meets are written by the two generators - `gen_register.py` for the page and the open file's header, and
`gen_verdicts.py` for the verdicts header. Run one and not the other and check_register refuses the tree with a
header still claiming the old count, which is how the Q486 close was caught on 2026-12-20.

Two more rules came out of the CI work, and they are the same shape as the ones above. GitHub keeps ten annotations
per step and drops the rest without saying so, so the CI failure summary carries the useful annotation first and
every annotation it writes says how many lines it left out: a channel that truncates silently lies about
completeness, exactly as a count over the wrong population does. And a number that a check is set from has to come
from a measurement taken where that check runs - fill_proof's 600-second timeout was never questioned because CBMC is
not installed on the development box, so the only place the proofs ran was the place the number was chosen (Q802).

And the sharpest one of the night, which belongs with them: a check that passes because it never finished is worse than no
check, because it counts. The cbmc plant scripts called cbmc with no bound, and in the authority script a timeout landed in
the else branch that is the "fail" it expects, so a hang could have read as a passing plant (Q805). Every call in those
scripts is bounded now, every plant prints its own elapsed seconds, and a timeout is the script's own failure.

Two notes for whoever runs the set from a sandbox next. The gate set takes longer than one tool call allows, and a
detached child is killed when the call returns - `nohup ... &` starts a run that dies with the shell that made it. What
works is `run.py --all --resume /tmp/hb-gates.jsonl` in successive calls: each one records what it finished against the
tree, the next continues, and the last prints the whole-set line from the recorded results. And a signal that arrives
while the runner is printing used to lose the partial reading it exists to print; Q818 made that handler safe.

## Building and checking

    # device build (ESP-IDF v5.5.6)
    . ~/esp-idf/export.sh && idf.py -B build build
    # the UI, on this machine
    cd host/render && make render && make tests && make docs-check && make sweep

`make sweep` renders every page on every board and counts failures; `make tests` runs the host unit tests; `make docs-check` checks that the documents agree with the claim register. The harness is for our own checking. It is not shipped, and the product has no simulation mode.

## Code inventory

### boards/

| File | What it is |
|---|---|

| `components/qareen/boards/hb_board_pins.h` | Default wiring for the reference ESP32-S3 board. Change here, not in drivers. |
| `components/qareen/boards/hb_board_profile.c` | Pin maps come from the vendor's own documentation; docs/REPO.md repeats the |
| `components/qareen/boards/hb_board_profile.h` | Board profiles. The firmware is one binary per board profile: the profile |
| `components/qareen/boards/hb_manifest_gen.c` | Do not edit this file: change the manifest and run the generator. |
| `components/qareen/boards/manifests/README.md` | the manifest fields, including the keyboard field order contract |
| `components/qareen/boards/manifests/cardputer.json` | board manifest: panel, pins, devices and input for cardputer |
| `components/qareen/boards/manifests/safe-s3.json` | board manifest: panel, pins, devices and input for safe-s3 |
| `components/qareen/boards/manifests/t-deck.json` | board manifest: panel, pins, devices and input for t-deck |
| `components/qareen/boards/manifests/t-display-s3.json` | board manifest: panel, pins, devices and input for t-display-s3 |
| `components/qareen/boards/manifests/t-embed-cc1101.json` | board manifest: panel, pins, devices and input for t-embed-cc1101 |
| `components/qareen/boards/manifests/t-embed.json` | board manifest: panel, pins, devices and input for t-embed |

### interfaces/

The HAL. Each file owns one kind of hardware and nothing above it knows which board it is on.

| File | What it is |
|---|---|

| `components/qareen/interfaces/hb_hal.h` | Hardware Abstraction Layer. Application and UI code never touch a driver |
| `components/qareen/interfaces/hb_hal_ble.c` | BLE scanning: the GAP discovery callback, a fixed device table, no connect |
| `components/qareen/interfaces/hb_hal_board.c` | board bring-up: detects the profile, starts I2C and SPI, reports the modules it found |
| `components/qareen/interfaces/hb_hal_gpio.c` | pin config, read and write, with the expander pins routed through here too |
| `components/qareen/interfaces/hb_hal_host.c` | Desktop backend used only by the UI render harness and the host unit tests. |
| `components/qareen/interfaces/hb_hal_input.c` | Encoder and switch. The only thing this file decides is what the person did; |
| `components/qareen/interfaces/hb_hal_ir.c` | The IR path needs the RMT encoder plus a calibrated carrier on the target |
| `components/qareen/interfaces/hb_hal_nfc.c` | Reader is detected over I2C; the ISO14443A polling loop still needs a |
| `components/qareen/interfaces/hb_hal_power.c` | HB_SIM_NO_ADC is set only for the emulator build. ESP-IDF's esp_adc component |
| `components/qareen/interfaces/hb_hal_sensor.c` | A driver is a table entry, not a branch in the app. Each entry names the module |
| `components/qareen/interfaces/hb_hal_storage.c` | total_kb = (uint32_t)(total / 1024); |
| `components/qareen/interfaces/hb_hal_subghz.c` | Transmit is not compiled in at all: the RF path is receive-only by design. |
| `components/qareen/interfaces/hb_hal_wifi.c` | REFUSED BY DESIGN. This file has no raw transmit path and must not grow one. |
| `components/qareen/interfaces/hb_panel.c` | panel init per board: SPI bus, reset and backlight sequence, then the flush handle |
| `components/qareen/interfaces/hb_panel.h` | Panel bring-up for the active board profile. Real esp_lcd drivers, not a |
| `components/qareen/interfaces/hb_radio.c` | One arbiter for everything that needs the radio stack. It used to live inside |

### core/

| File | What it is |
|---|---|

| `components/qareen/src/core/hb_app.c` | app registry and the stack apps run on, with the memory ceiling per app |
| `components/qareen/src/core/hb_app.h` | An application manifest plus its lifecycle hooks. Applications are registered |
| `components/qareen/src/core/hb_boottrust.c` | A manifest with no signature is not a weaker check, it is none: refuse it |
| `components/qareen/src/core/hb_boottrust.h` | What the device knows about the manifest it booted under. |
| `components/qareen/src/core/hb_boottrust_card.c` | boot trust read from the card rather than the chip, for boards without eFuse use |
| `components/qareen/src/core/hb_caps.c` | App id to required capability. One table, so the mapping can be reviewed in |
| `components/qareen/src/core/hb_caps.h` | What this board can actually do, and which apps that leaves. |
| `components/qareen/src/core/hb_chain.c` | Genesis is all zeroes: the first record links to nothing that came before it. |
| `components/qareen/src/core/hb_chain.h` | Evidence chain. h_i = SHA-256(h_{i-1} || counter_u32_le || record). |
| `components/qareen/src/core/hb_claim.c` | how many independent rules back a finding, and what that lets the UI claim |
| `components/qareen/src/core/hb_claim.h` | Claim policy for detections. One rule on its own is a low-confidence |
| `components/qareen/src/core/hb_claims.c` | The register is header-only today; this TU exists so the table is compiled |
| `components/qareen/src/core/hb_claims.h` | The claim register (defect B6). Every user-visible claim the UI can make is an |
| `components/qareen/src/core/hb_config.c` | configuration store: defaults, load, save, and the getters the rest of the tree uses |
| `components/qareen/src/core/hb_config.h` | configuration keys and the config API |
| `components/qareen/src/core/hb_console.c` | The serial console, in two surfaces. |
| `components/qareen/src/core/hb_console.h` | A small console on the UART. Read-only commands answer without a secret; the |
| `components/qareen/src/core/hb_crypto.c` | Two signature schemes, on purpose, because the platform forces it: |
| `components/qareen/src/core/hb_crypto.h` | Specific refusals. A verifier that fails with a generic error is a verifier |
| `components/qareen/src/core/hb_detect.c` | Windows and thresholds: file 19, 19.2. Every one of these numbers is a |
| `components/qareen/src/core/hb_detect.h` | The defensive rule engine: pure functions over frames and a clock. |
| `components/qareen/src/core/hb_effect.c` | the effect record: what an authorized action did, to what target, with what proof |
| `components/qareen/src/core/hb_effect.h` | Running an effect, and recording what actually happened. |
| `components/qareen/src/core/hb_event.c` | the event bus: subscriptions by type, dispatched off the calling task |
| `components/qareen/src/core/hb_event.h` | event types and the subscribe/publish API |
| `components/qareen/src/core/hb_evidence.c` | The chain head and the number of records it covers. Loaded from the case |
| `components/qareen/src/core/hb_evidence.h` | Minimal, real evidence handling: write the artifact, hash it, then record it. |
| `components/qareen/src/core/hb_gate.c` | The scope holds the token's fields; rebuild just enough of a token to ask the |
| `components/qareen/src/core/hb_gate.h` | One gate for every effect that reaches outside this device. |
| `components/qareen/src/core/hb_keys.h` | Compiled-in verification keys, indexed by key id, so a key rotation adds an id |
| `components/qareen/src/core/hb_lock.c` | lock screen: PIN hash with a salt, attempt counting, and the lockout window |
| `components/qareen/src/core/hb_lock.h` | Device lock. What it is: a PIN that stops someone holding the device from |
| `components/qareen/src/core/hb_log.c` | log ring buffer, with optional persistence to the card |
| `components/qareen/src/core/hb_log.h` | log levels, the ring size, and the HB_LOGx macros |
| `components/qareen/src/core/hb_manifest.c` | signed manifest decoding and the target check against the running profile |
| `components/qareen/src/core/hb_manifest.h` | Update manifest. One canonical encoding, no optional fields, no duplicate |
| `components/qareen/src/core/hb_perm.c` | runtime permissions: what this session has been granted, and the grant call |
| `components/qareen/src/core/hb_perm.h` | permission bits and the perm API |
| `components/qareen/src/core/hb_proto.c` | Every entry below is a rewrite from public documentation of the protocol, not |
| `components/qareen/src/core/hb_proto.h` | Protocol tables, written by us from public documentation. |
| `components/qareen/src/core/hb_rsn.c` | 802.11 RSN information element parsing, for the frames the detector reads |
| `components/qareen/src/core/hb_rsn.h` | What the RSN element of a beacon tells us about management frame protection. |
| `components/qareen/src/core/hb_scope.c` | One parser, in the module that has to police a /0 on its own. |
| `components/qareen/src/core/hb_scope.h` | The live scope. It is not a form the operator filled in: it is the content of |
| `components/qareen/src/core/hb_store.c` | capture records on the card: encode, decode and the per-kind directory |
| `components/qareen/src/core/hb_store.h` | The capture store: one file format for anything this device captures, and the |
| `components/qareen/src/core/hb_sys.c` | Nothing has been read yet: every figure starts with no source, so the |
| `components/qareen/src/core/hb_sys.h` | Where each figure came from. The UI draws these, so a value the HAL could |
| `components/qareen/src/core/hb_task.c` | tr = (tramp_t){ t, fn, arg }; |
| `components/qareen/src/core/hb_task.h` | task and queue helpers used by the core |
| `components/qareen/src/core/hb_time.c` | Monotonic from the first millisecond: uptime is known, the date is not. |
| `components/qareen/src/core/hb_time.h` | The device has no battery-backed clock. A boot-time RTC re-init and the FAT |
| `components/qareen/src/core/hb_token.c` | A text field is NUL padded and must carry at least one printable byte. Reading |
| `components/qareen/src/core/hb_token.h` | A signed scope token: the thing that makes the gate a loosener instead of a |
| `components/qareen/src/core/hb_types.h` | Qareen core types. No hardware dependencies. |
| `components/qareen/src/core/hb_versions.h` | Versions that make a finding reproducible. A detection is only as good as the |

### net/

| File | What it is |
|---|---|

| `components/qareen/src/net/hb_netmgr.c` | A device that has never been configured has no token and no password until |
| `components/qareen/src/net/hb_netmgr.h` | The management surface. Off by default, and when it is on it answers only to a |
| `components/qareen/src/net/hb_web.c` | The token is echoed into the links so the page is usable, which is exactly |
| `components/qareen/src/net/hb_web.h` | The HTTP surface. Every request needs the device token; the file endpoints are |

### ui/

| File | What it is |
|---|---|

| `components/qareen/src/ui/hb_appbox.c` | A bordered word. The scope, the claim and the SIM tag are all drawn with this |
| `components/qareen/src/ui/hb_appbox.h` | Every application screen is the same object: one hairline frame, an identity |
| `components/qareen/src/ui/hb_design.h` | Qareen design system tokens. Generated by tools/gen_c.py. |
| `components/qareen/src/ui/hb_display.c` | LVGL port. The resolution and the panel come from the active board profile; |
| `components/qareen/src/ui/hb_display.h` | Attach the focus group the UI created to the input device. Called from the UI |
| `components/qareen/src/ui/hb_font_12x24.c` | Opts: --bpp 1 --size 24 --format lvgl --font /tmp/spleen/spleen-2.1.0/spleen-12x24.otf --range 0x20-0x7E,0xB0,0xB7 --lv-font-name  |
| `components/qareen/src/ui/hb_font_16x32.c` | Opts: --bpp 1 --size 32 --format lvgl --font /tmp/spleen/spleen-2.1.0/spleen-16x32.otf --range 0x20-0x7E,0xB0,0xB7 --lv-font-name  |
| `components/qareen/src/ui/hb_font_32x64.c` | Opts: --bpp 1 --size 64 --format lvgl --font /tmp/spleen/spleen-2.1.0/spleen-32x64.otf --range 0x20-0x7E,0xB0,0xB7 --lv-font-name  |
| `components/qareen/src/ui/hb_font_5x8.c` | Opts: --bpp 1 --size 10 --format lvgl --font /tmp/spleen/spleen-2.1.0/spleen-8x16.otf --range 0x20-0x7E,0xB0,0xB7 --lv-font-name h |
| `components/qareen/src/ui/hb_font_6x12.c` | Opts: --bpp 1 --size 12 --format lvgl --font /tmp/spleen/spleen-2.1.0/spleen-6x12.otf --range 0x20-0x7E,0xB0,0xB7 --lv-font-name h |
| `components/qareen/src/ui/hb_font_8x16.c` | Opts: --bpp 1 --size 16 --format lvgl --font /tmp/spleen/spleen-2.1.0/spleen-8x16.otf --range 0x20-0x7E,0xB0,0xB7 --lv-font-name h |
| `components/qareen/src/ui/hb_icons_px.h` | Qareen pixel icons. GENERATED by tools/gen_icons.py - do not edit. |
| `components/qareen/src/ui/hb_logo_px.h` | Qareen mark: MONOLITH, the chosen direction. GENERATED from its tables. |
| `components/qareen/src/ui/hb_screens.h` | The first tile that can open, for the initial focus. NULL before the build. |
| `components/qareen/src/ui/hb_theme.c` | Montserrat: LVGL's tables, chosen by size class. The Spleen conversion described in this audit was reference work and never entered the tree. |
| `components/qareen/src/ui/hb_theme.h` | SIGNAL. One palette, one accent, hairlines instead of boxes. Tokens come from |
| `components/qareen/src/ui/hb_toolkit.c` | Port of docs/UI/signal.py Geo. The rail is measured from the longest pillar |
| `components/qareen/src/ui/hb_toolkit.h` | Geometry for one panel. Every number a screen needs comes from here: no |
| `components/qareen/src/ui/hb_ui.c` | The recovery page exists only after a boot that was not verified. |
| `components/qareen/src/ui/hb_ui.h` | The capability register: the list, and the detail page for one claim. |
| `components/qareen/src/ui/hb_widgets.c` | Every icon is a 1 bpp pixel grid from hb_icons_px.h, generated by |
| `components/qareen/src/ui/hb_widgets.h` | The one pixel blitter. Icons, the mark and the toolkit tiles all go through |
| `components/qareen/src/ui/screen_boot.c` | The five-stage intro. Stage 1 is the mark, 2 the board, 3 the self test, |
| `components/qareen/src/ui/screen_caps.c` | The capability register, drawn. |
| `components/qareen/src/ui/screen_home.c` | The launcher, built from the toolkit instead of a flex column of cards. |
| `components/qareen/src/ui/screen_lock.c` | Four digits, one knob. Turn changes the digit under the cursor, press moves to |
| `components/qareen/src/ui/screen_recovery.c` | The recovery page: what the device knows about the image it is running, in |
| `components/qareen/src/ui/screen_settings.c` | settings screen: permissions, board capabilities and the display options |

### apps/

One file per app. Every app fills the same interface (`hb_apps.h`), which is why a page can be laid out by the same code on four different screens.

| File | What it is |
|---|---|

| `components/qareen/src/apps/app_ble.c` | The observer caveat, in the list rather than above it: on a 135 px board it took |
| `components/qareen/src/apps/app_csi.c` | Channel state information as a motion sensor: a still room gives a flat |
| `components/qareen/src/apps/app_defense.c` | The receive-only caveat, in the list rather than beside it: it is nine lines on a |
| `components/qareen/src/apps/app_files.c` | Heights from the region (D93), the app_ble shape: the body takes what the |
| `components/qareen/src/apps/app_gpio.c` | GPIO, built on the app box. This is the small-options case on purpose: five |
| `components/qareen/src/apps/app_ir.c` | Heights from the region (D93). The note lives in the body: it is four lines |
| `components/qareen/src/apps/app_logs.c` | Heights from the region (D93), the app_ble shape: the body takes what the |
| `components/qareen/src/apps/app_mission.c` | The scope-token caveat, in the list rather than beside it: on a 170 px board it |
| `components/qareen/src/apps/app_monitor.c` | Two rows rather than one long value: "34%  (214 KB free)" does not fit a |
| `components/qareen/src/apps/app_nfc.c` | The reader is on a shared bus, so it is claimed for the duration of the |
| `components/qareen/src/apps/app_recon.c` | demonstrate the gate against three candidate targets |
| `components/qareen/src/apps/app_sensors.c` | The probe found a chip this build has no driver for. Name the chip |
| `components/qareen/src/apps/app_settings.c` | Heights from the region (D93). The bar is built first so its height is |
| `components/qareen/src/apps/app_subghz.c` | Heights from the region (D93). No button bar on this page, so the body takes |
| `components/qareen/src/apps/app_terminal.c` | HB shell. Every command declares the permission it needs and the dispatcher |
| `components/qareen/src/apps/app_wifi.c` | Wi-Fi Lab, built on the app box. This is the many-options case: ten rows, a |
| `components/qareen/src/apps/apps_registry.c` | the app list: one register call per app, and the order they appear in |
| `components/qareen/src/apps/hb_apps.h` | the app interface every app fills in: id, title, build, tick, key handling |
| `components/qareen/src/apps/hb_apps_ui.c` | The height is the panel's own content, not a number the app guessed: a |

### host/tests

The suites that run on this machine, so a refusal path is checked on every push rather than on a board.

| File | What it is |
|---|---|
| `host/tests/test_gate.c` | the one gate: a vector per refusal path, and the accept path |
| `host/tests/test_token.c` | the signed scope token: format, window, scope, effects, and the refusal order |
| `host/tests/test_crypto.c` | the crypto layer, with a vector per refusal |
| `host/tests/test_detect.c` | the defensive rule engine, as a contract of vectors |
| `host/tests/test_rsn.c` | the RSN information element parser |
| `host/tests/fuzz_rsn.c` | mutation fuzzing for that parser, built with the sanitizers on |
| `host/tests/Makefile` | builds and runs them; mbedcrypto comes from the ESP-IDF tree |
| `host/tests/fixtures/` | the vectors the suites read |

`make tests` in `host/render` runs the gate suite (38 checks) and the token suite (30 checks).

### tools/

Generators. Their output is committed, so a build does not need them.

| File | What it is |
|---|---|
| `tools/boardgen.py` | reads the board manifests and writes `hb_manifest_gen.c` |
| `tools/gen_icons.py` | writes the pixel icon and logo tables |
| `tools/station/README.md` | the reserved path for the provisioning station: what it will hold, and that nothing is implemented yet |

### host harness and tests

| File | What it is |
|---|---|

| `host/render/Makefile` | builds the UI sources for the desktop harness; not part of the firmware |
| `host/render/check_layout.py` | the layout checker: flags clipped text and anything past the frame |
| `host/render/lv_conf.h` | LVGL configuration for the host build, matched to the firmware one |
| `host/render/main_render.c` | Renders the real UI sources to PNG-ready frames. Not part of the firmware. |
| `host/render/stubs.c` | host stubs for the ESP-IDF calls the UI sources make |
| `host/render/sweep.sh` | renders every page on every board and counts failures |

### root

| File | What it is |
|---|---|

| `CMakeLists.txt` | project definition and the component list |
| `README.md` | what the project is, how to build it, and the no-hardware statement |
| `sdkconfig.defaults` | build defaults: flash size, partition table, LVGL options |
| `partitions.csv` | partition layout |
| `LICENSE` | licence text |
| `NOTICE` | third-party notices with source commits |
| `dependencies.lock` | locked component versions |

## Boards

Read from `components/qareen/boards/manifests/`.

| Board | Screen | Input | Devices declared |
|---|---|---|---|
| cardputer | 240x135 | KEYBOARD_MATRIX | KEYBOARD, IR, SD, BATTERY |
| safe-s3 | no display | NONE | NONE |
| t-deck | 320x240 | TRACKBALL | SX1262, KEYBOARD, TRACKBALL, SD, BATTERY |
| t-display-s3 | 170x320 | NONE | SD |
| t-embed-cc1101 | 170x320 | ENCODER | CC1101, PN532, IR, ENCODER, SD, BATTERY |
| t-embed | 170x320 | ENCODER | ENCODER, SD, BATTERY |

`t-watch-s3` is not in this table on purpose: it has a capability row and no manifest, because its pins are not confirmed. D97 keeps it off the supported set until it either gets a manifest with its real input declared or stays out. That is a structural gap, not an oversight.

## Peripherals and sensors, as the code sees them

| Peripheral | Where it lives | State |
|---|---|---|
| Display | `hb_panel.c`, per-board init sequences | driven; every board renders |
| Encoder / trackball / switch | `hb_hal_input.c` | driven (encoder, trackball, button) |
| Matrix keyboard (Cardputer, 56 keys) | `hb_hal_input.c` | driven, hardware-unverified (D99) |
| I2C keyboard (T-Deck, 0x55 + interrupt) | not written | reported as undriven |
| IR | `hb_hal_ir.c` | driven (receive and transmit) |
| NFC (PN532) | `hb_hal_nfc.c` | driven, owns the shared I2C bus |
| Sub-GHz (CC1101 / SX1262) | `hb_hal_subghz.c` | driven |
| Wi-Fi | `hb_hal_wifi.c` | driven |
| BLE | `hb_hal_ble.c` | driven (scan only) |
| Battery and power | `hb_hal_power.c` | driven |
| SD card | `hb_hal_storage.c` | driven |
| Sensors | `hb_hal_sensor.c` | driven where a board declares one |

## Not proven

Plainly, so an auditor does not have to infer it from the sections below:

- **Nothing has run on hardware.** Every driver is compile-verified; every screen is
  render-verified on this machine. No board has been flashed.
- **No end-to-end signed token has been produced here.** The device verifies tokens and
  the policy vectors pass, but the signer is the provisioning station, which is a separate
  tool and is not in this repository (`tools/station/README.md`).
- **The token tests use a stand-in signature.** The host vectors in
  `host/tests/test_token.c` use a 32-bit hash where the real signature goes, and the file
  header says so. Passing those tests proves the policy and the refusal order, not the
  signature.
- **Revocation does not exist.** A valid token is valid until it expires.
- **Screens are measured as frames, not on a panel.** The layout numbers are real for the
  rendered frame; what a panel does with the same margins is unverified.
- **Both keyboards are unproven on a board.** The Cardputer's matrix driver has never seen
  a keypress, and the T-Deck's keyboard has no driver yet.

## Fragile places

Known, written down, and not hidden:

1. **No hardware.** Every driver is compile-verified only. The first board to arrive will find things the compiler cannot: pin orders, timings, and the polarity of a signal someone else's documentation described.
2. **Cardputer keyboard pin order** (D99): the select lines are in decoder bit order in the manifest; the read lines follow the documentation's order. Both are unverified on a board. The first test is that the top-left key types a backtick.
3. **T-Deck keyboard** is unwritten, and the reason first recorded for that was wrong: the bus is not held by the NFC driver. `hb_hal_board.c` installs it on `HB_I2C_PORT` and the sensor and probe code are already clients, so the keyboard is another client of a shared bus (D100). What is missing is the module's wire protocol: what a read returns and what must be written first is not in this tree, and inventing it is what D97 refuses. Next step: read LilyGo's keyboard firmware, record the protocol with its source, then write the driver as a polled client (D100).
4. **Missing-pin gap**: a board whose manifest declares a device the pins do not cover reports the device as absent rather than guessing a pin.
5. **`t-watch-s3`**: capability row without a manifest (D97). Off the supported set.
6. **The signed scope token has two halves and only one of them is here.** The device half is built and in this firmware: `hb_token.c`/`hb_token.h` verify a token's format, its signature over the header as well as the body, its window, its scope and its effects, and refuse in a fixed order with a distinct reason for each step; the policy vectors are in `host/tests/test_token.c` and run in `make tests`. The signing half is the provisioning station, a separate tool by design: the key must never sit on the device, so nothing in the firmware can mint a token and no screen can show an authorisation that was not received. The station is not in this repository and its tooling does not exist yet, which is recorded in `docs/AUTH/scope-token.md`; the signing key is decided as the DS peripheral path, the same one that signs the evidence head. So no end-to-end signed token has been produced here: the host vectors use a 32-bit hash as a stand-in for the signature and say so in the file header. Revocation is not built either: a valid token is valid until it expires, and revoking one early needs a distribution path and a list on the device, neither of which exists.
7. **The BLE page at 320 px** is measured and closed: on the T-Deck (320x240) the longest line ends at x=307, 13 px inside the right edge, the lowest text ends at y=205, and no row is cut. The same check on t-embed, t-display-s3 and the Cardputer (240x135, margin 8 px) is clean too. This is a measurement of the rendered frame, not of a panel: what a real panel does with those margins is still unverified.
8. **Layout**: the app region is measured, the bar is built before the body, and the body is cut to whole rows. A page that cannot fit its chrome gets a different shape rather than shaved padding (D96).

## What is deliberately not here

- No simulation mode, and no synthetic data in the product. Fixture data in the harness is captioned by the harness, which never ships.
- No jammers, no credential collection, and no active test without a signed scope and a confirmation step.
- No code copied from a licence that would infect this one. Behaviour is reimplemented; MIT sources keep their attribution and commit in the file header.

## Next run: the design headers move out of docs (planned, not started)

Order, and the reason for each step:

1. `docs/UI/tools/gen_c.py:164-165` and `tools/gen_icons.py:385` write `docs/UI/firmware/hb_theme.h` and
   `docs/UI/firmware/hb_icons.h` into the docs tree. Point both at the build's generated include directory
   (`HB_GEN_INCLUDE`, `build/esp-idf/qareen/gen`), which is already on the include path, so a build regenerates what it
   reads instead of reading a copy committed by hand. `hb_logo.h` and `qareen_logo.h` are written by `gen_icons.py`
   too and move with them.
2. `components/qareen/src/ui/hb_theme.h:6` cites `docs/UI/firmware/hb_theme.h`. It must cite the generator and the
   commit instead, because after step 1 that path holds nothing.
3. Delete the four committed headers from `docs/UI/firmware/`, and delete the unread palette copy at
   `components/qareen/src/ui/hb_design.h:92-100` (Q504: `hb_pal_signal_t` and `hb_pal_signal` are cited nowhere but
   their own definitions).
4. Q504's provenance half closes with this, and its row and the commit message must both carry the sentence: after
   this, no committed file claims to be generated by something that does not generate it.
5. Device build plus both gate sets before the commit lands. If a gate reads a frame drawn from the palette, expect a
   diff and read it rather than accepting it: the deleted copy was never the live spelling.
