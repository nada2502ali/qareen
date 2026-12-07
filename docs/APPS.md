# The apps, described from the code

One row per app the launcher can show. Every statement below is read from the
file named in the row; nothing here describes intent.

The two axes are the ones agreed for the register: **evidence** is what kind of
proof exists (NONE, SIMULATED, ON_HARDWARE), **confirmation** is whether the
effect was read back (NONE, READ_BACK), and **decision** is BUILT, GATED or
REFUSED. A row cannot claim READ_BACK without a named test id.

No app below has evidence above NONE: there is no board, and the host harness
draws frames rather than running an app against hardware. That is the honest
state of every row in this table and it is the first thing a reader should see.

| App | What the code does | Needs | Driven by | What you see or keep | Register | Evidence | Confirmation | Decision |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Wi-Fi Lab | `app_wifi.c`: acquires the radio, `hb_hal_wifi_scan(12000)`, lists up to 24 APs with SSID, BSSID, channel, RSSI; selecting one fills a detail line | Wi-Fi radio (every board) | Encoder or buttons | A list, and a detail line per AP. Nothing is saved | C10 WI-FI SCAN, UNPROVEN | NONE | NONE | BUILT |
| BLE Lab | `app_ble.c`: `hb_hal_ble_scan(8000)`, lists up to 24 devices with name, first three address bytes, RSSI | BLE radio (every board) | SCAN button | A list with colour by signal. Nothing saved | C11 BLE SCAN, UNPROVEN | NONE | NONE | BUILT |
| GPIO | `app_gpio.c`: one pin, `hb_hal_gpio_config/write/read`, TOGGLE and READ | GPIO (every board) | TOGGLE, READ | The level it wrote and the level it read back, as text | C16 GPIO, UNPROVEN | NONE | NONE | BUILT |
| Sensors | `app_sensors.c` reads each sensor the HAL enumerates. The HAL now holds a driver table: SHT3x has a real driver (single shot, six bytes, two CRC8 checks, temperature and humidity), and a chip the probe finds with no table entry is reported as "no driver: <chip>" | I2C sensors | READ NOW | One row per channel, or the chip name and the reason it cannot be read | C28 SENSORS, UNPROVEN | NONE | NONE | BUILT |
| System Monitor | `app_monitor.c`: SoC temperature, internal RAM, PSRAM, storage used, uptime, radio mode and owner, dropped events | none (reads the system state) | None, it is a live view | Seven readings, with colour thresholds | C04 SHARED RADIO, PROVEN on the host build only | NONE | NONE | BUILT |
| IR Lab | `app_ir.c`: 26 lines. Draws presence, then two rows that say "driver pending". No capture, no transmit, no callback | IR transceiver | None | Three text rows. It is a stub | C15 IR TRANSMIT, UNPROVEN | NONE | NONE | BUILT |
| Sub-GHz Lab | `app_subghz.c`: 32 lines. Draws module presence and `hb_hal_subghz_status()`, and states "Transmit not compiled in". No receive list, no capture | CC1101 | None | Three text rows. Status only | C12 SUB-GHZ RX, UNPROVEN | NONE | NONE | BUILT |
| NFC Lab | `app_nfc.c`: acquires the radio for NFC, `hb_hal_nfc_poll()` for a UID, prints the UID or "no tag / polling not enabled in this build"; emulation row says "not implemented" | PN532 on I2C | POLL TAG | The UID string, or the reason there is none | C14 NFC READ UID, UNPROVEN | NONE | NONE | BUILT |
| Defense Center | `app_defense.c`: takes the radio in monitor mode, `hb_hal_wifi_promiscuous(true, frame_cb)`, counts beacons and deauth frames; the state row says "MONITORING, NO FRAMES" when polls come back empty rather than showing a green running state | Wi-Fi radio in monitor mode | START / STOP | Counters and a state word. Receive only | C29 DEFENCE MONITOR, UNPROVEN | NONE | NONE | BUILT |
| CSI Motion | `app_csi.c`: `hb_hal_wifi_csi(true, csi_cb)`, counts packets, computes a metric against a baseline | Wi-Fi CSI | START / STOP | Packets, metric, baseline | C26 CSI MOTION, UNPROVEN | NONE | NONE | BUILT |
| Mission Center | `app_mission.c`: shows the active assessment, its name, target, confirmed flag and the out-of-scope block count; SAVE NOTE writes through `hb_evidence_write()` | Storage | SAVE NOTE | A case directory with the note and its SHA-256. The hash is not chained (see CURATION.md) | C30 ASSESSMENT PLANNER, NOT VERIFIED | NONE | NONE | GATED |
| Asset Recon | `app_recon.c`: 51 lines. Tests a fixed list of candidate addresses with `hb_scope_allows()` and prints in scope or refused | none | EVALUATE | A verdict per candidate. It enumerates nothing | C31 ASSET RECON, NOT VERIFIED | NONE | NONE | GATED |
| Files | `app_files.c`: lists the storage root through `opendir`, directories first | Storage | REFRESH | The directory listing | C32 FILE BROWSER, UNPROVEN | NONE | NONE | BUILT |
| Logs | `app_logs.c`: the bounded event log, with a persist toggle and clear | Storage for persistence | PERSIST, CLEAR | Log lines and the dropped count | C33 EVENT LOG, UNPROVEN | NONE | NONE | BUILT |
| Settings | `app_settings.c`: 54 lines. Shows the granted permission mask and a motion toggle, and opens the settings screen | none | MOTION, ALL SETTINGS | Two controls. The rest of the settings live on the settings screen | C35 SETTINGS, UNPROVEN | NONE | NONE | BUILT |
| Terminal | `app_terminal.c`: a shell with permission-checked commands, including radio state, scope state and module list | none | On-screen command buttons | Text output in the app | C34 CONSOLE, UNPROVEN | NONE | NONE | BUILT |

## The rows that do not flatter the code

- **IR Lab is a stub.** 26 lines, no capture, no transmit, no callback. It draws
  three rows and one of them says "driver pending" twice. The register calls
  C15 IR TRANSMIT UNPROVEN; the truth is weaker than that word implies: there is
  nothing to exercise.
- **Sub-GHz Lab shows status and nothing else.** No receive list, no capture, no
  buffer. C12 SUB-GHZ RX is UNPROVEN, but a user opening the app cannot receive
  anything either, so the row should say implemented-and-unexercised only after
  there is something to exercise.
- **Sensors has one real driver and one honest refusal.** The SHT3x path is real:
  single shot, six bytes, both CRC8s checked, temperature and humidity computed
  from the raw counts. Everything else the probe finds is reported as a chip with
  no driver, which is a fact about this build rather than a guess. Before this
  change the app printed "driver pending" for both cases and named neither.
- **Asset Recon evaluates a hard-coded candidate list.** It demonstrates the scope
  gate, which is worth having, but it is not reconnaissance and the name says it
  is.
- **Settings holds two controls.** The permission mask is read-only and the motion
  toggle is one key. It is a doorway to the settings screen, not a settings app.
- **System Monitor is the one app that is fully real today**, and its register row
  is the only one whose evidence is not NONE, because the host build reads the
  same system state the device would.

## What is missing from this table on purpose

No app claims ON_HARDWARE. The harness can produce SIMULATED for a screen that
renders, and even that is not wired yet. Until a board runs an app and reads its
effect back, every row above sits at evidence NONE, and the register should say
so in the same words.
