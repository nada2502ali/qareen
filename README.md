<img src="assets/banner.png" alt="Qareen: a horned ghost lit in green above a band of circuit traces, the word Qareen and the line portable security platform" width="100%">

<p align="center">
  <a href="https://github.com/nada2502ali/qareen/actions/workflows/gates.yml"><img src="https://github.com/nada2502ali/qareen/actions/workflows/gates.yml/badge.svg" alt="the gate set, on every push to main"></a>
  <a href="https://github.com/nada2502ali/qareen/actions/workflows/build.yml"><img src="https://github.com/nada2502ali/qareen/actions/workflows/build.yml/badge.svg" alt="the firmware build, on a release tag"></a>
</p>

<p align="center"><sub>The first badge is the gate set, which runs on every push to main and builds the firmware in its device-build job. The second is the firmware build, which runs only when a release tag is cut, so it reads "no status" between releases.</sub></p>

<p align="center"><sub>Four of the gates are quarantined rather than passing when their rows are red: editing (Q726), citations (Q742), negative-controls-a and negative-controls-b (Q747). All four have been parked since 2026-12-11, so a green gates badge does not mean every gate passed.</sub></p>

# Qareen

A handheld security platform for ESP32-S3 boards. It has never run on hardware.

- **Sees the air, and joins it.** Wi-Fi access points and BLE devices by channel, address and signal. Wi-Fi can join a network you name, or run its own access point, and transmit on either; BLE listens. Nothing transmits until a person starts it.
- **Counts attacks in progress.** Beacon and deauthentication frames, from traffic already there.
- **Asks for a scope first.** A named target, a window and a confirmation before anything active. Anything outside it is refused and counted.
- **Writes a record.** Hash-linked pages on the card, checkable later. It shows a page was not altered. It does not show who wrote it.

<table class="strip">
<tr>
<td align="center" width="33%"><img src="site/assets/screens/launcher.png" width="210" alt="The application grid on a 170x320 panel"><br><sub><em>The application grid. A host-rendered frame, not a photograph of a device.</em></sub></td>
<td align="center" width="33%"><img src="site/assets/screens/scope.png" width="210" alt="Defense Watch, counting frames already in the air"><br><sub><em>Defense Watch. A host-rendered frame, not a photograph of a device.</em></sub></td>
<td align="center" width="33%"><img src="site/assets/screens/logbook.png" width="210" alt="The Logbook, showing one missing page in a sealed chain"><br><sub><em>The Logbook. A host-rendered frame, not a photograph of a device.</em></sub></td>
</tr>
</table>

It also refuses: no jamming, no deauthentication, no credential capture, no flooding, no radio transmit. These are missing from the source, not hidden behind a setting.

## The board

| Board | What it is | Panel | Input |
|---|---|---|---|
| LilyGo T-Embed CC1101 | CC1101, PN532, encoder | ST7789 170x320 | Rotary knob |
| LilyGo T-Embed | encoder, SD, battery; no radio | ST7789 170x320 | Rotary knob |
| LilyGo T-Deck | SX1262, I2C keyboard, trackball | ST7789 320x240 | Keyboard, trackball |
| M5Stack Cardputer | 56-key matrix keyboard | ST7789V2 240x135 | Keyboard |
| LilyGo T-Display S3 | SD, battery | ST7789 170x320, 8-bit parallel | USB serial |

The image builds for all five of those boards, the flasher offers four, and the T-Display S3 is built and not published
yet; `safe-s3` has a row too and is not a board - it is the image-fit measurement.

## Flash it

The browser flasher writes the image over USB from Chrome or Edge, with no toolchain:
[nada2502ali.github.io/qareen](https://nada2502ali.github.io/qareen/).

```bash
git clone -b v5.5.6 --depth 1 --recurse-submodules https://github.com/espressif/esp-idf.git
cd esp-idf && ./install.sh esp32s3 && . ./export.sh
cd qareen && idf.py -B build set-target esp32s3 build
idf.py -B build -p /dev/ttyACM0 flash monitor
```

About 1.7 MB against a 6 MB application partition. Nothing has been flashed, so a first boot is an experiment: no panel in this project has ever been lit. `docs/FLASHING.md` has the rest.

## What has been proven

| On a host | On hardware |
|---|---|
| Unit suites, application-layer cases, a harness that draws every screen on every board with a panel, and gates that check the board tables and the docs against the code. | Nothing. No Qareen image has run on a board. |

The register has 32 capability rows: 0 proven, 23 unproven, 0 unverified, 0 refused, 9 absent. One row, the evidence chain, has been exercised against a host harness and records that as simulated. The device draws the same register on its Capabilities screen.

The measurements that would close the rest are in `docs/HARDWARE-VERIFICATION.md`. Three of the sixteen applications are screens with no working path behind them yet, and their rows say so.

## Licence

Apache License 2.0, copyright 2026 Nada Ali. Keep the notices, keep `NOTICE`, mark changed files, no warranty.

LVGL (MIT), ESP-IDF (Apache 2.0) and the Montserrat and Font Awesome glyph tables (SIL OFL 1.1) are listed in `NOTICE`. Bruce is AGPL-3.0 and was read, not copied.

Two private keys are committed as test fixtures: `test-only-evidence-signing.key.pem` and `test-only-manifest-signing.key.pem`, both under `host/tests/fixtures/`.

Their private halves are public on purpose, so the host suites can sign and verify without a device.

A signature against either one proves only that the signer held this repository, and no device can trust them: a device build that could reach them fails to compile.

## Read more

[The site](https://nada2502ali.github.io/qareen/) · [Claim register](docs/CLAIMS.md) · [Hardware verification](docs/HARDWARE-VERIFICATION.md) · [Gates](docs/GATES.md) · [Flashing](docs/FLASHING.md) · [Decisions](docs/DECISIONS.md) · [Lawful use](docs/LAWFUL-USE.md)

`components/qareen` is the firmware, `main/` the entry point, `host/` the renderer and tests, `site/` the install page.

