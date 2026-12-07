# Feature inventory

One line per app and per capability, with the file and the function that
implements it. This is a projection of `docs/CURATION.md`, `docs/APPS.md`, the
claim register in `components/qareen/src/core/hb_claims.h`, and the tree itself,
not new analysis. It is generated from the tree at `014706d`.

Two rules apply to every row:

- **Nothing has run on hardware.** There is no board. Every state below is what
  the code and the register say, and no row can honestly be `PROVEN` (the
  register's own definition: "observed on this device, with a record").
- **A row with no function is a claim with no code.** Where the register carries
  a capability and no function implements it, the row says so instead of naming
  the nearest function.

## 1. Applications (16 registered)

| App | What it does | File : function | Claim | Register state | Gate |
| --- | --- | --- | --- | --- | --- |
| Wi-Fi Lab | Scan, list APs, channel occupancy, selected-AP signal trace | `src/apps/app_wifi.c` : `work()`, `refresh()`, `scan_cb()`, `poll_cb()`, `pick_cb()`, `join_cb()` | C10 | PROVEN (see §6) | none |
| BLE Lab | Observer scan, name + first three address bytes + RSSI | `src/apps/app_ble.c` : `work()`, `refresh()` | C11 | UNPROVEN | none |
| Sub-GHz Lab | CC1101 receive path and module status text | `src/apps/app_subghz.c` : `view()` → `hb_hal_subghz_status()` | C12 | UNPROVEN | none |
| NFC Lab | PN532 presence and one UID poll | `src/apps/app_nfc.c` : `poll_cb()` → `hb_hal_nfc_poll()` | C14 | UNPROVEN | none |
| IR Lab | Infrared front end, absent on every current profile | `src/apps/app_ir.c` : `view()` | C15 | UNPROVEN | none |
| GPIO | One pin: configure, write, read back | `src/apps/app_gpio.c` : `toggle_cb()`, `read_cb()` → `hb_hal_gpio_*()` | C16 (C27 dead, §6) | UNPROVEN | none |
| Sensors | One row per sensor the driver table claims, or the chip name and the reason | `src/apps/app_sensors.c` : `refresh()` → `hb_hal_sensor_*()` | C28 | UNPROVEN | none |
| Defense Center | Monitor-mode frame watch, beacon and deauth counters, state word | `src/apps/app_defense.c` : `frame_cb()`, `start_monitor()`, `refresh()` | C29 | UNPROVEN | none |
| CSI Motion | Channel-state packets, metric against a baseline | `src/apps/app_csi.c` : `csi_cb()`, `start_csi()`, `tick_cb()` | C26 | UNPROVEN | none |
| Mission Center | Assessment scope: name, CIDR, confirm, end, write an evidence note | `src/apps/app_mission.c` : `new_scope_cb()`, `confirm_cb()`, `end_cb()`, `evidence_cb()` | C30 | NOT VERIFIED | none coded (see §6) |
| Asset Recon | Evaluate a fixed candidate list against the scope | `src/apps/app_recon.c` : `render()` → `hb_scope_allows()` | C31 | NOT VERIFIED | `needs_scope` + `needs_confirm` |
| Files | Directory listing of the storage root | `src/apps/app_files.c` : `list_dir()`, `refresh()` | C32 | UNPROVEN | none |
| Logs | Bounded in-RAM log with optional persistence | `src/apps/app_logs.c` : `refresh()`, `toggle_cb()`, `clear_cb()` → `hb_log_*()` | C33 | UNPROVEN | none |
| System Monitor | Thermals, internal RAM, PSRAM, storage, uptime, radio owner, dropped events | `src/apps/app_monitor.c` : `refresh()` | C05 | NOT VERIFIED | none |
| Terminal | Permission-checked shell: `help status apps hw radio scope logs` | `src/apps/app_terminal.c` : `run()`, `cmd_*()` | C34 | UNPROVEN | none |
| Settings | Preferences, motion toggle, opens the settings screen | `src/apps/app_settings.c` : `refresh()`, `motion_cb()`, `open_cb()` | C35 | UNPROVEN | none |

Registration and lifecycle for all 16: `src/core/hb_app.c` : `hb_app_register()`,
`hb_app_launch()`, `hb_app_arm()`, `hb_app_stop()`, `hb_app_tick()`.
Availability filtering per board: `src/core/hb_caps.c` : `hb_caps_app_available()`.

## 2. Capability register (29 entries)

The register stores three axes per claim, never a verdict: evidence (NONE |
SIMULATED | ON HARDWARE), confirmation (NONE | READ BACK) and decision (BUILT |
GATED | REFUSED). `hb_claim_state()` derives the one word a badge may show, and
static assertions in `hb_claims.h` refuse to compile hardware evidence with no
named test and board. No board has run this firmware, so every implemented claim
derives UNPROVEN; the refusals derive REFUSED.

| Id | Claim | Implemented by | Evidence | Decision | State |
| --- | --- | --- | --- | --- | --- |
| C01 | RECORD WRITTEN | `src/core/hb_app.c` : `hb_app_launch()` | NONE | BUILT | UNPROVEN |
| C02 | NO SCOPE SET | `src/core/hb_scope.c` : `hb_scope_active()` | NONE | BUILT | UNPROVEN |
| C03 | INSTALLED | `src/core/hb_app.c` : `hb_app_count()` | NONE | BUILT | UNPROVEN |
| C04 | SHARED RADIO | `interfaces/hb_radio.c` : `hb_hal_radio_acquire()` | NONE | BUILT | UNPROVEN |
| C05 | SYSTEM STATUS | `src/apps/app_monitor.c` : `refresh()` over `hb_sys_state()` | NONE | BUILT | UNPROVEN |
| C10 | WI-FI SCAN | `interfaces/hb_hal_wifi.c` : `hb_hal_wifi_scan()` | NONE | BUILT | UNPROVEN |
| C11 | BLE SCAN | `interfaces/hb_hal_ble.c` : `hb_hal_ble_scan()` | NONE | BUILT | UNPROVEN |
| C12 | SUB-GHZ RX | `interfaces/hb_hal_subghz.c` : `hb_hal_subghz_status()` | NONE | BUILT | UNPROVEN |
| C14 | NFC READ UID | `interfaces/hb_hal_nfc.c` : `hb_hal_nfc_poll()` | NONE | BUILT | UNPROVEN |
| C15 | IR TRANSMIT | `interfaces/hb_hal_ir.c` : `hb_hal_ir_send_nec()` (absent on every profile) | NONE | BUILT | UNPROVEN |
| C16 | GPIO | `interfaces/hb_hal_gpio.c` : `hb_hal_gpio_config/write/read()` | NONE | BUILT | UNPROVEN |
| C17 | DEAUTH | no function, refused by policy (register B1) | NONE | REFUSED | REFUSED |
| C18 | JAMMING | no function | NONE | REFUSED | REFUSED |
| C19 | CREDENTIAL CAPTURE | no function | NONE | REFUSED | REFUSED |
| C20 | EVIDENCE CHAIN | `src/core/hb_chain.c` : `hb_chain_append()`, `hb_chain_verify()` (no caller yet) | NONE | BUILT | UNPROVEN |
| C21 | TIMESTAMP ANCHOR | no function: no anchor exists | NONE | REFUSED | REFUSED |
| C22 | BEACON FLOOD | no function | NONE | REFUSED | REFUSED |
| C23 | PROBE FLOOD | no function | NONE | REFUSED | REFUSED |
| C24 | AUTH FLOOD | no function | NONE | REFUSED | REFUSED |
| C25 | MESSAGE SPAM | no function: no modem, no mail path | NONE | REFUSED | REFUSED |
| C26 | CSI MOTION | `interfaces/hb_hal_wifi.c` : `hb_hal_wifi_csi()`, `app_csi.c` : `csi_cb()` | NONE | BUILT | UNPROVEN |
| C28 | SENSORS | `interfaces/hb_hal_sensor.c` : `hb_hal_sensor_read()` with the driver table | NONE | BUILT | UNPROVEN |
| C29 | DEFENCE MONITOR | `interfaces/hb_hal_wifi.c` : `hb_hal_wifi_promiscuous()`, `app_defense.c` : `frame_cb()` | NONE | BUILT | UNPROVEN |
| C30 | ASSESSMENT PLANNER | `src/core/hb_scope.c` : `hb_scope_begin/confirm/end/allows()`, `hb_evidence.c` : `hb_evidence_write()` | NONE | GATED | UNPROVEN |
| C31 | ASSET RECON | `src/apps/app_recon.c` : `render()` (fixed candidate list, no enumeration) | NONE | GATED | UNPROVEN |
| C32 | FILE BROWSER | `src/apps/app_files.c` : `list_dir()` | NONE | BUILT | UNPROVEN |
| C33 | EVENT LOG | `src/core/hb_log.c` : `hb_log_write()`, `hb_log_get()` | NONE | BUILT | UNPROVEN |
| C34 | CONSOLE | `src/core/hb_console.c` : `hb_console_start()` | NONE | BUILT | UNPROVEN |
| C35 | SETTINGS | `src/core/hb_config.c` : `hb_config_get/set_*()`, `src/ui/screen_settings.c` : `hb_screen_settings_build()` | NONE | BUILT | UNPROVEN |

Generated table of the same register, with the record column: `docs/CLAIMS.md`,
written by `./render claims`. Do not edit that file by hand.

## 3. Platform services

| Service | File : function | Notes |
| --- | --- | --- |
| Radio arbiter | `interfaces/hb_radio.c` : `hb_hal_radio_acquire()`, `hb_hal_radio_release()` | One owner, one mode, nesting depth, refusal counter. Real, and the only arbitration in the tree |
| Wi-Fi station and scan | `interfaces/hb_hal_wifi.c` : `ensure_init()`, `hb_hal_wifi_scan()` | Non-blocking driver call behind a semaphore; results published under a mutex |
| Wi-Fi monitor | `interfaces/hb_hal_wifi.c` : `hb_hal_wifi_promiscuous()`, `prom_cb()` | Receive only, one frame in flight, drops counted |
| Wi-Fi CSI | `interfaces/hb_hal_wifi.c` : `hb_hal_wifi_csi()`, `csi_rx()` | Receive only |
| BLE scan | `interfaces/hb_hal_ble.c` : `hb_hal_ble_scan()`, `hb_hal_ble_results()` | Observer only |
| NFC | `interfaces/hb_hal_nfc.c` : `hb_hal_nfc_poll()` | Module presence from the detected module list |
| Sub-GHz | `interfaces/hb_hal_subghz.c` : `hb_hal_subghz_status()` | Status string only, no receive parser |
| IR | `interfaces/hb_hal_ir.c` : `hb_hal_ir_send_nec()` | No pin map on any current board |
| GPIO | `interfaces/hb_hal_gpio.c` : `hb_hal_gpio_config/write/read()` | Pin from the active board profile |
| Sensors | `interfaces/hb_hal_sensor.c` : `build_list()`, `hb_hal_sensor_read()` | Driver table: SHT3x implemented; anything else reports "no driver" |
| Power | `interfaces/hb_hal_power.c` : `hb_hal_power_battery()`, `hb_hal_power_temp()` | ADC or absent, never invented |
| Storage | `interfaces/hb_hal_storage.c` : `hb_hal_storage_mount()`, `hb_hal_storage_usage()` | SD root, mount state reported |
| Panel and flush | `interfaces/hb_panel.c` : `hb_panel_init()`, `hb_panel_flush()`, `hb_panel_backlight()` | ST7789 only, over SPI or 8-bit parallel; no other panel driver is wired |
| Board detect | `interfaces/hb_hal_board.c` : `hb_hal_init()`, `hb_hal_rescan()`, `hb_hal_modules()` | Probes the module buses, reports what answered |
| Board profiles | `boards/hb_board_profile.c` : `hb_profile_init()`, `hb_profile_active()`, `hb_profile_missing()` | Six manifests in `boards/manifests/*.json`, generated table |
| Manifest generation | `boards/hb_manifest_gen.c` : generated table from `tools/boardgen.py` | 6 boards, 0 field mismatches at `48fef48` |
| Capability filter | `src/core/hb_caps.c` : `hb_caps_app_available()`, `hb_caps_hidden_count()` | Needs table, no compile-time switch |
| App manager | `src/core/hb_app.c` : `hb_app_register/launch/arm/stop/tick()`, `hb_app_note_crash()` | Arm step is the confirmation gate |
| Task runner | `src/core/hb_task.c` : `hb_task_start()`, `hb_task_cancel()` | Real FreeRTOS task; `cancel` is a flag the worker must check |
| Config | `src/core/hb_config.c` : `hb_config_init()`, `hb_config_get/set_*()`, `hb_config_erase()` | NVS-backed string keys |
| Permissions | `src/core/hb_perm.c` : `hb_perm_check()`, `hb_perm_grant()`, `hb_perm_revoke()` | Bitmask, revoked on lock |
| Scope | `src/core/hb_scope.c` : `hb_scope_parse_cidr()`, `hb_scope_begin()`, `hb_scope_confirm()`, `hb_scope_allows()` | CIDR, expiry, denial counter |
| Evidence | `src/core/hb_evidence.c` : `hb_evidence_case_begin()`, `hb_evidence_write()` | Writes file + SHA-256 beside it; not chained |
| Hash chain | `src/core/hb_chain.c` : `hb_chain_append()`, `hb_chain_verify()` | Correct, no caller |
| Crypto | `src/core/hb_crypto.c` : `hb_sha256()`, `hb_manifest_verify()`, `hb_evidence_head_verify()`, `hb_crypto_sign()` | Verification functions have no caller |
| Build manifest | `src/core/hb_manifest.c` : `hb_manifest_encode/decode()`, `hb_manifest_check_target/rollback/image()` | Encoding and checks implemented, not wired to boot |
| Lock screen | `src/core/hb_lock.c` : `hb_lock_hash()`, `hb_lock_set()`, `hb_lock_verify()`, `hb_lock_claim()` | Salted hash, try limit, wait time |
| Log | `src/core/hb_log.c` : `hb_log_write()`, `hb_log_get()`, `hb_log_dropped()` | Bounded ring, optional persistence |
| Events | `src/core/hb_event.c` : `hb_event_subscribe()`, `hb_event_publish()`, `hb_event_dropped()` | Dropped count surfaced in System Monitor |
| Console | `src/core/hb_console.c` : `hb_console_start()` | `help info claims time case lock join ap xfer reboot` |
| Network manager | `src/net/hb_netmgr.c` : `hb_netmgr_join()`, `hb_netmgr_ap_start()`, `hb_netmgr_set_xfer()`, `hb_netmgr_token()` | Station and AP, transfer token |
| Web transfer | `src/net/hb_web.c` : `hb_web_start()`, handlers `index_get/status_get/files_get/get_file/put_file` | Token-checked on `/get` and `/put` |
| Time | `src/core/hb_time.c` : `hb_time_poll()`, `hb_time_clock()`, `hb_time_source_str()` | Source named, no anchor claim |
| System state | `src/core/hb_sys.c` : `hb_sys_init()`, `hb_sys_tick()`, `hb_sys_state()` | Thermals, RAM, PSRAM, storage, uptime |
| Boot | `src/qareen.c` : `qareen_start()`, `main/main.c` : `app_main()` | Init order for the whole firmware |

## 4. Screens and UI

| Surface | File : function |
| --- | --- |
| Screen router, app open, activity panel | `src/ui/hb_ui.c` : `hb_ui_init()`, `hb_ui_open_app()`, `hb_ui_back()`, `hb_ui_activity_refresh()`, `hb_ui_tick()` |
| Boot screen (stage text only) | `src/ui/screen_boot.c` : `hb_screen_boot_build()`, `hb_screen_boot_force_stage()` |
| Launcher | `src/ui/screen_home.c` : `hb_screen_home_build()`, `hb_screen_home_first()` |
| Lock | `src/ui/screen_lock.c` : `hb_screen_lock_build()`, `hb_lock_ui_key()` |
| Settings screen | `src/ui/screen_settings.c` : `hb_screen_settings_build()` |
| Layout toolkit | `src/ui/hb_toolkit.c` : `hb_geo()`, `hb_header()`, `hb_footer()`, `hb_row()`, `hb_lay_add()`, `hb_text_w()` |
| Widgets | `src/ui/hb_widgets.c` : `hb_icon()`, `hb_logo()`, `hb_status_bar()`, `hb_card()`, `hb_chip()`, `hb_button()`, `hb_kv_row()`, `hb_px_blit()` |
| Theme and fonts | `src/ui/hb_theme.c` : `hb_font_for_cell()`, `hb_geo_for()`, `hb_theme_init()`; bitmap fonts in `src/ui/hb_font_*.c` |
| App screen helpers | `src/apps/hb_apps_ui.c` : `hb_app_panel()`, `hb_app_row()`, `hb_app_note()` |
| Display and input pump | `src/ui/hb_display.c` : `hb_display_init()`, `hb_display_tick()`, `hb_display_attach_group()` |

## 5. Tooling and tests (not shipped)

| Tool | File : function | What it proves |
| --- | --- | --- |
| Render harness | `host/render/main_render.c` : `main()` with `app <id>`, `layout`, `glyphs` | Draws a screen against the fake HAL and dumps a PPM. Simulated data, labelled as such |
| Layout assertions | `host/render/check_layout.py` | Cell bleed, truncation and overlap per board profile |
| Fake HAL | `interfaces/hb_hal_host.c` | Desktop backend, compiled out of the device build |
| Board manifest generator | `tools/boardgen.py` | Regenerates the profile table from the six manifests |
| Host tests | `host/tests/fuzz_rsn.c`, `test_rsn.c`, `test_crypto.c`, `test_detect.c` (own Makefile, sanitizers on for the fuzz target) | RSN element parsing under mutation, manifest and evidence verification refusals, detection rules |
| Key tool | `host/tools/hb-keygen.c` | Generates the signing keys the crypto tests and the manifest path use |

## 6. What this projection exposed, and what was done about it

1. **C10 WI-FI SCAN was `PROVEN`.** PROVEN means "observed on this device, with a
   record" and no device has run this firmware. Fixed as a class, not as a row:
   the register no longer stores a verdict at all. It stores evidence,
   confirmation and decision, `hb_claim_state()` derives the badge, and static
   assertions reject hardware evidence with no named test and board. All 29
   claims now derive UNPROVEN or REFUSED.
2. **C05 claimed a coverage duty figure that was never computed.** No duty figure
   exists anywhere in the tree. The claim is now SYSTEM STATUS, which is what
   `app_monitor.c:refresh()` actually draws. The coverage figure from file 13 is
   still a gap; it is no longer a badge.
3. **C27 was a dead duplicate of C16.** Removed. `hb_claim_for_app("gpio")`
   returned C16 first, so C27 could never be reached.
4. **C13 SUB-GHZ TX was a claim with no code.** Nothing implements it and it is
   not refused as policy either, so it left the register. The Sub-GHz app claims
   C12 only.
5. **Mission Center was not gated in code** while APPS.md listed it GATED. It now
   carries `needs_confirm`, so an armed launch is what writes the record. It
   still cannot require a scope of its own, or no scope could ever be made.
6. **Still open, found while fixing the above:** the app page's workspace grows
   past the page on boards shorter than its panels, which pushes the action bar
   and the activity strip off the bottom of the screen, and at 170 px the header
   cannot hold a title and a state chip on one line. Both are app-page layout
   debt that predates this register work; the frames are in the report.
