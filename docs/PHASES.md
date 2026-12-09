# Phases and what is real

Honest status. "Compile-verified" means it builds and links for ESP32-S3; it does
not mean it ran. Nothing in this repository has executed on a physical board yet,
so every hardware row below is unproven until someone flashes it.

## Phase 1: core, HAL, UI shell, app set

| Area | State |
| --- | --- |
| Event bus, log ring, config store, task supervisor, permission broker, scope gate, evidence chain | written, compile-verified, host unit tests pending |
| HAL: board, Wi-Fi, BLE, IR, NFC, Sub-GHz, GPIO, sensors, storage, power | written behind one interface; every call may answer "no such hardware" |
| Board profiles (T-Embed CC1101, T-Deck, T-Display S3, Cardputer, safe fallback) | written, compile-verified |
| Panel drivers: ST7789 over SPI, ST7789 over 8-bit parallel | written, compile-verified, never run on glass |
| Input drivers: encoder, trackball, I2C keyboard, 74HC138 matrix | written (`hb_input_indev.c`, `hb_reader.c`), compile-verified and frame-verified on the host, never run on a board |
| UI: theme, widgets, status bar, dock, launcher, settings, boot screen, 15 app screens | written; visual language frozen pending the new design system |
| OTA, evidence export, remote interface | specified in DECISIONS, not implemented |

## Per-app behaviour

Every app is gated the same way: it declares permissions, the launch path asks
the permission broker, and offensive apps additionally require a confirmed
assessment scope plus an explicit confirmation. When the hardware is absent the
app opens and says so; it never shows a scan, a device or a reading it did not
receive.

| App | With hardware | Without hardware |
| --- | --- | --- |
| Wi-Fi Lab | passive scan through the radio, list of APs with channel and RSSI | opens, states no scan results, SCAN returns nothing and logs it |
| BLE Lab | passive scan, device list with address type and RSSI | same, empty and honest |
| Sub-GHz Lab | CC1101/SX1262 receive, captured frames with frequency and modulation | reports the radio is absent |
| NFC Lab | PN532 reader, tag UID and type | reports the reader is absent |
| IR Lab | receive and replay through the IR HAL | reports the emitter is absent |
| GPIO | pin read/write through the HAL | reports no GPIO map for the profile |
| Sensors | temperature, battery, storage from the HAL | shows nothing rather than a number |
| Defense Center | receive-only monitoring, frame counters | counters stay at zero, state says monitoring unavailable |
| Monitor | passive observation of the selected radio | states the radio is absent |
| Mission Center | scope record, target list, evidence timeline | same, with no scope |
| Asset Recon | gated: refuses to open without a confirmed scope | shows "This application only runs inside a confirmed assessment scope." |
| Files | SD file manager over VFS | reports no card |
| Logs | the log ring, filterable | works, it is memory only |
| Terminal | operator tool with logged elevation | works against the local shell |
| Settings | permissions, board, profile, device id, uptime, storage | same, with unknown board |

## Board matrix

A board is listed as supported only when its panel and input drivers exist and
its boot self-test passes on hardware. Today that is true for none of them.

| Board | Profile | Panel driver | Input driver | Self-test on hardware |
| --- | --- | --- | --- | --- |
| LilyGo T-Embed CC1101 | yes | ST7789 SPI, written | encoder, written, never run on a board | not run |
| LilyGo T-Deck | yes | ST7789 SPI, written | trackball + I2C keyboard, written, never run on a board | not run |
| LilyGo T-Display S3 | yes | ST7789 8-bit parallel, written | none (no input) | not run |
| M5Stack Cardputer | yes | ST7789 SPI, written | 74HC138 matrix keyboard, written, never run on a board | not run |
| Generic ESP32-S3 (safe profile) | yes | none, headless | none | n/a |

Boot behaviour: the profile is chosen at build time, then the firmware probes the
radios the profile claims. If a probeable claim does not answer, the board drops
to the safe profile, logs the missing devices and reports `known=false`.

## Not an ESP-IDF target

Flipper Zero is an STM32WB55 device. It is not an ESP32 and cannot be built with
ESP-IDF, so supporting it would be a separate port of the core and UI onto STM32
with its own HAL. That is out of scope for this firmware and is not on any phase
list. The same firmware shape could be ported later; nothing here pretends it
runs on a Flipper today.

## What still needs a real board

- Panel init sequence per board: the ST7789 init, colour order and gap for each
  panel are written from the vendor tables but have never lit a screen.
- Radio paths: CC1101 register access, PN532 polling, SX1262 bring-up. Written
  against the datasheets, never executed.
- Input drivers, then the boot self-test that asserts display, radios, storage
  and input per board.
- Power: battery ADC scaling and the charger ICs differ per board and are
  unverified.
- Timing and memory under load: LVGL frame rate, buffer sizes and stack budgets
  on a 240 MHz part.

## Phase items from the feature matrix

Taken from docs/FEATURE-MATRIX.md, which is sourced from the four reference trees.
Build now: passive Wi-Fi scan, receive-only packet monitor, BLE scan, Sub-GHz
receive and capture, IR receive and replay, NFC read, GPIO tools, SD file
manager, settings, clock, CSI motion detection, fox hunt, GPS on boards that have
it, LoRa on T-Deck.
Build changed: Sub-GHz replay only with test captures and a recorded
authorisation; every radio feature reports a measured result.
Defer: NFC write and emulate (hardened loader first), 125 kHz RFID, iButton and
1-Wire, Bad USB over native USB, U2F, Ethernet, scripting (needs process
isolation first).
Refuse: deauth, evil portal, beacon spam, BLE spam for v1, credential capture,
phishing templates, impersonation, pretexts, implants, masquerade. The seven
refusals from file 11 are shown as refused in the matrix rather than omitted.

## Large panels

The profile layer now carries a size class (small up to 320x240, medium up to
480x320, large 800x480, xl 1024x600 and above) computed from the panel geometry,
so layout asks for a class instead of assuming a handheld panel. No large-panel
board profile is added yet: a profile needs a panel whose init sequence and pin
map can be sourced, and none has been sourced to that standard.

What ESP32-S3 can actually drive at those sizes, as arithmetic rather than
measurement, so treat it as a ceiling to verify on hardware: an RGB565 frame is
800x480x2 = 768 KB, or 1024x600x2 = 1.2 MB. Two full frame buffers therefore need
1.5 MB and 2.4 MB of PSRAM respectively, which the 8 MB parts can hold. A 40 MHz
SPI panel moves about 20 MB/s, so a full-frame flush is roughly 26 fps at 800x480
and 16 fps at 1024x600 before any UI work; an RGB parallel panel at 16 MHz pixel
clock can reach 60 fps but competes with PSRAM bandwidth. Partial rendering with
two 40-line buffers, which the display port already uses, is what makes the small
panels smooth and is the only way the large ones will be usable until a real panel
is measured.
