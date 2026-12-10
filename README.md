<img src="assets/banner.png" alt="Qareen: portable security platform for ESP32-S3" width="100%">

# Qareen

A portable security platform for ESP32-S3 handhelds. Qareen is a launcher, an application
manager with real permissions, and a hardware abstraction layer that reports what is actually
wired to the board, with applications in three groups: offensive testing inside a confirmed
scope, defensive monitoring, and system hardening. This repository is the firmware. It builds
with ESP-IDF v5.5.6 and produces one flashable image.

**Status: it compiles, and nothing has run on hardware.** The image builds and links for
esp32s3 on the T-Embed CC1101 profile: 1,738,880 bytes, about 1.7 MB, against a 6 MB
application partition. No
physical board was available while it was written, so no Qareen image has been flashed to a
device. Every table below describes what the code does, not what a device has been seen doing.

That distinction is the point of the project. The firmware keeps a claim register,
[docs/CLAIMS.md](docs/CLAIMS.md), where every capability it can report is a row with a state:
PROVEN, UNPROVEN or REFUSED. A row becomes PROVEN only when it has been exercised on hardware
with a read-back and a named test. Today the register reads **30 claims: 0 proven, 21 unproven,
9 refused**, and the device draws that same register on its Capabilities screen. Nothing in this
README claims more than the register does.

It is one of two ledgers in this repository. The other is the audit ledger, which counts something
different, so the two numbers will not match; the section on tests and gates explains what each one
is.

## What the code does today

Compile-verified for esp32s3. Not yet observed on a board.

| Area | What is there |
|---|---|
| Boot | Board probe, boot intro with a per-step timeout, then the launcher; a probe that fails falls back to the safe profile instead of rebooting |
| Launcher | LVGL 9.2, resolution taken from the active board profile, status bar, system readings, mission scope state, application grid, dock |
| Application manager | Per-app manifests, permission gate, scope gate, arm-to-launch, one restart after a crash |
| HAL | Wi-Fi scan (passive), BLE observer scan, GPIO, I2C sensor inventory, storage, power, and a radio arbiter that grants one owner at a time |
| Panel | ST7789 over SPI through `esp_lcd`; a board with no panel driver runs headless and logs that it is doing so |
| Wi-Fi Lab / BLE Lab | Passive scan with RSSI and channel or address lists; nothing is transmitted |
| Defense Center | Beacon and deauthentication counters from frames already in the air; receive only |
| Mission Center | Assessment scope, explicit confirmation, out-of-scope counter, evidence write before an offensive app may start |
| Evidence | Hash-linked record on the FAT storage partition, verified on demand from the card. The hash chain and the eFuse seal prove a record was not altered after it was written; nothing in the shipped firmware proves who wrote it |
| Files / Logs / Monitor / Settings / Terminal | Working screens with honest empty states, plus a console on UART0 with a fixed command set |

## What is absent on purpose

- **No RF transmit.** No Sub-GHz transmit, no NFC write and no IR transmit code exists in this
  tree. The HAL functions that would do it record `HB_ERR_NO_HW` or return `HB_ERR_NOT_IMPL`.
- **No deauthentication, beacon flood, credential capture, access-point impersonation or remote
  shell.** Absent from the source, not hidden behind a build flag. Nine rows in the register are
  REFUSED, and the gate code refuses them before it looks at a scope, a token or a grant.
- **No over-the-air update path.** There is no `esp_ota` call, no partition switch and no
  rollback. Two OTA partitions exist in the partition table; nothing uses them yet.
- **No simulation mode.** Where hardware is missing, the screen says "not present" rather than
  drawing a plausible value.
- **No proven behaviour.** See the register. This is the first thing to read before believing
  any row above.

## Install

### From a browser

The install page flashes the board over WebSerial from a Chromium browser, with no toolchain
and no drivers beyond the USB serial one. It is in [site/](site/) and is published by
[`.github/workflows/pages.yml`](.github/workflows/pages.yml) on a release tag.

It currently offers the T-Embed CC1101 build, because that is the profile the firmware is built
for. Other boards are listed and marked unsupported, with what has to exist before they can be
flashed from the page: a per-board build artefact from the release, and a manifest entry beside
it. See [site/README.md](site/README.md).

### From a release

```bash
python -m esptool --chip esp32s3 -p /dev/ttyACM0 write_flash 0x0 qareen-factory.bin
```

`qareen-factory.bin` is the merged image (bootloader, partition table, application) built by the
`build` workflow and attached to the release. `qareen.bin` alone is the application image, for a
board that already has the bootloader and partition table.

### From source

```bash
# ESP-IDF v5.5.6
git clone -b v5.5.6 --depth 1 --recurse-submodules https://github.com/espressif/esp-idf.git
cd esp-idf && ./install.sh esp32s3 && . ./export.sh

cd qareen
idf.py -B build set-target esp32s3
idf.py -B build build
idf.py -B build -p /dev/ttyACM0 flash monitor
```

[`docs/FLASHING.md`](docs/FLASHING.md) has the toolchain packages, the partition table, the
first-boot sequence and the manual esptool command per board.

LVGL is vendored rather than committed, so a source archive has no `components/lvgl`. Run
`make -C host/render vendor` once to fetch LVGL 9.2.2, the version the tree is built against.

## Tests and gates

The project's claim is not that it works. It is that **every capability claim is held by
something that can fail**, and that a gate which stops running is a failure rather than a pass.
[docs/GATES.md](docs/GATES.md) is the contract: for each gate it gives the command, the exit
code and the exact last line a passing run prints, because a gate that lies is the defect this
repository has spent the most time fixing. Two examples from that history: a tests gate that
counted the list of suites instead of the run, and a pre-push hook whose set contained no gate
that used the chip compiler, so thirty-one green gates sat on a tree that had not compiled for
the target in three commits.

```bash
make -C host/render vendor          # once, fetches LVGL
make -C host/render tests           # unit suites
make -C host/render applayer        # application layer cases
make -C host/render sweep           # renders every screen on every board with a panel
sh   host/render/check_bars.sh      # action bars on every page
make -C host/render callers         # no definition without a caller
make -C host/render board-manifest  # board lists agree across Kconfig, manifests and code
make -C host/render docs-check      # docs/CLAIMS.md still matches the register in the code
```

CI runs those, plus the two things a developer box usually cannot: CBMC proofs of the
permission gate and the fill path (`host/tests/cbmc/run.sh`), the mutation plants that fail when
a proof is weakened, and the fuzzers for the record and protocol parsers. `.githooks/pre-push`
refuses a push that has not run the device build, and `--no-verify` is recorded as a push with
no result rather than a push that passed.

Where a claim cannot be held by anything yet, the register says UNPROVEN and names what would
close it. That is the honest majority today.

### Two registers, two jobs

Two ledgers live here and their numbers do not match, because they count different things.

[docs/CLAIMS.md](docs/CLAIMS.md) is the short public list: 30 capability claims, each with the
evidence that would make it PROVEN, and the numbers quoted above come from it. It asks
one question, whether the product's claims are proven on hardware.

[docs/REGISTER.md](docs/REGISTER.md) is the audit ledger: the defect and question rows turned up
while building the tree, each with how its claim is held today in a single word. `rule` means a
named check goes red when the behaviour breaks, and was watched going red. `frame` means a named
frame shows it and the record carries the fact. `read` means only the source shows it. `none`
means nothing has observed it. It asks a different question, whether each finding is actually held
rather than described.

A short list of proven claims beside a long ledger of open rows is the expected shape of an early
build. Neither number corrects the other.

## Board support

One firmware per board profile. The profile is chosen at build time
(`main/Kconfig.projbuild`), and at boot the firmware probes the peripherals the profile claims;
if one does not answer it falls back to the safe profile and says so.

| Board | Profile | Hardware the profile claims | State |
|---|---|---|---|
| LilyGo T-Embed CC1101 | `t-embed-cc1101` | ST7789 170x320, CC1101, PN532, encoder | Default profile, and the only build the install page offers |
| LilyGo T-Deck | `t-deck` | ST7789 320x240, SX1262, I2C keyboard, trackball | Profile and pins in the tree; no separate build |
| LilyGo T-Embed | `t-embed` | ST7789 170x320, encoder, SD, battery, no radio | Profile and pins in the tree; no separate build |
| LilyGo T-Display S3 | `t-display-s3` | ST7789 170x320, 8-bit parallel | Profile and pins in the tree; no separate build |
| M5Stack Cardputer | `cardputer` | ST7789V2 240x135, 56-key matrix keyboard | Profile and pins in the tree; no separate build |
| Generic ESP32-S3 | `safe-s3` | No panel, no radios, serial log only | The fallback profile |

Each profile is a JSON manifest under `components/qareen/boards/manifests/`, generated into
`hb_manifest_gen.c`. The pin maps are read from each vendor's own documentation, and
[docs/BOARD-PROFILES.md](docs/BOARD-PROFILES.md) records where each one came from. A pin list
read from a document is UNVERIFIED until a probe on that board confirms it, which is why none of
these rows says "supported".

## Repository layout

```
main/                            entry point only: app_main calls qareen_start()
components/qareen/src/core/      app manager, permissions, scope, evidence, log, config, console
components/qareen/src/ui/        design tokens and theme, widgets, screens, LVGL port
components/qareen/src/apps/      one file per application: manifest plus screen
components/qareen/src/net/       management access point and the HTTP surface
components/qareen/interfaces/    the only code that touches a driver
components/qareen/boards/        board profiles and the generated profile table
components/lvgl/                 LVGL 9.2.2, vendored, not committed
docs/                            method, reference study, plan, decisions, gates, claim register
host/                            desktop renderer, unit suites, CBMC harnesses (not in the image)
site/                            the browser install page
```

The platform is one component, so a second product can depend on it without inheriting an
application. Nothing above `interfaces/` includes a driver header.

## Documentation

| File | What it holds |
|---|---|
| [docs/CLAIMS.md](docs/CLAIMS.md) | every capability claim with its state and what would close it |
| [docs/GATES.md](docs/GATES.md) | what a passing run looks like, gate by gate |
| [docs/FLASHING.md](docs/FLASHING.md) | flash from a clean machine, and the first boot |
| [docs/RECOVERY.md](docs/RECOVERY.md) | how a person with a USB cable gets a board back |
| [docs/WORKING-METHOD.md](docs/WORKING-METHOD.md) | the fixed study, plan, review, implement order |
| [docs/REFERENCE-STUDY.md](docs/REFERENCE-STUDY.md) | Bruce and Marauder: licences, architecture, what was taken |
| [docs/PLAN.md](docs/PLAN.md) | architecture, milestones, acceptance tests |
| [docs/PLAN-REVIEW.md](docs/PLAN-REVIEW.md) | the review of that plan before any code |
| [docs/DECISIONS.md](docs/DECISIONS.md) | decisions with their reasons |
| [docs/PHASES.md](docs/PHASES.md) | per-app behaviour with and without hardware |
| [docs/REPO.md](docs/REPO.md) | how this repository is pushed, and how to revoke that access |
| [docs/LAWFUL-USE.md](docs/LAWFUL-USE.md) | the line the project draws, and why |

The analysis is public here: what each capability can and cannot conclude, why the refused ones
are refused, what the defect register found, the licensing position. The operational mechanics
are not, because those are the things the product refuses to ship.

## Licence

Apache License 2.0. Copyright 2026 Nada Ali.

In plain words: anyone may use, modify and redistribute this firmware, including in a commercial
product, as long as they keep the copyright and licence notices, pass on the licence text, keep
the NOTICE file, and mark the files they changed. The licence also grants a patent licence, and it
comes with no warranty.

See [LICENSE](LICENSE) for the terms and [NOTICE](NOTICE) for the third-party components: LVGL
(MIT), ESP-IDF (Apache-2.0), and the Montserrat and Font Awesome glyph tables (SIL OFL 1.1).
Bruce is AGPL-3.0 and was read, not copied.

Two private keys are in the tree, and they are test fixtures:
`host/tests/fixtures/test-only-evidence-signing.key.pem` and
`host/tests/fixtures/test-only-manifest-signing.key.pem`. Nothing in the firmware and nothing in
the build trusts either one: no device key exists to match them (the register carries that gap as
Q652), and the only readers are the host tests that check signatures. They are here so those tests
have a fixed key to sign and verify with. They are not credentials for anything, and they have
never been used against a repository, a service or a board.
