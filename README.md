# Qareen

A portable security platform for ESP32-S3: a launcher, an application manager with real
permissions, a HAL that tells the truth about what is plugged in, and applications across three
pillars - offensive testing inside a confirmed scope, defensive monitoring, and system hardening.

This repository is the firmware. It builds with ESP-IDF v5.5.6 and produces a single flashable
image.

**Status: builds clean, not yet run on hardware.** The image compiles and links for esp32s3
(`build/qareen.bin`, 1,738,880 bytes on the T-Embed CC1101 profile). No physical board was available, so nothing below has been
verified on silicon. Everything that follows says what the code does, not what a device has been
seen doing.

## What works in this build

| Area | State |
|---|---|
| Boot -> launcher | LVGL UI, 800x480, boot splash then home |
| Launcher | status bar, system gauges, mission scope state, application grid, dock |
| Application manager | manifests, permission gate, scope gate, arm-to-launch, crash restart once |
| HAL | Wi-Fi scan (non-blocking), BLE observer scan, GPIO, I2C sensor inventory, storage, power |
| Board detection | I2C/SPI probes with chip-ID checks, safe `core-s3` default when unknown |
| Wi-Fi Lab | passive scan, RSSI/channel list, radio mode lease |
| BLE Lab | observer scan, address/RSSI list |
| Defense Center | passive beacon/deauth counters, receive only |
| Mission Center | assessment scope, explicit confirmation, out-of-scope counter, evidence write |
| Asset Recon | scope gate demonstration (active enumeration is phase 2) |
| Files / Logs / Monitor / Settings / Terminal | working, with honest empty states |

## What is deliberately absent

- No simulation mode. Where hardware is missing, the UI says "not present".
- No RF transmit: no Sub-GHz transmit, no NFC write, no IR transmit code exists in this build.
- No credential capture, no access-point impersonation, no deauthentication injection, no
  remote shell. Absent from the codebase, not hidden behind a flag.
- No over-the-air update path. This table used to claim two slots, mark-valid and
  rollback; there is no `esp_ota` call, no partition switch and no rollback in the
  tree, so the claim is gone until the code is. What exists is a manifest
  verification primitive in `hb_crypto.c` that nothing calls yet.
- Offensive applications refuse to start without a confirmed assessment scope.

## What this repository publishes, and what it withholds

The analysis is public. What each capability can and cannot conclude, why the
refused ones are refused, what the literature says, what the defect register found,
the licensing position, and the lessons from other firmwares: all of it is here,
including the parts that are uncomfortable for the project.

The operational mechanics are not. No file here contains frame construction, a
step-by-step for a rogue access point, a deauthentication burst, or a
credential-capturing surface, because those are exactly the things the product
refuses to ship, and publishing the recipe would undo the refusal. They are held in
an internal register outside this repository. A refusal whose reasoning is shown and
whose recipe is withheld is a stronger position than either publishing everything or
saying nothing.

## Build

```bash
# ESP-IDF v5.5.6
git clone -b v5.5.6 --depth 1 --recurse-submodules https://github.com/espressif/esp-idf.git
cd esp-idf && ./install.sh esp32s3 && . ./export.sh

cd qareen
idf.py -B build set-target esp32s3
idf.py -B build build
```

Output: `build/qareen.bin`. Flashing instructions, including the exact esptool command, are
in [docs/FLASHING.md](docs/FLASHING.md).

### Building from a bare archive

LVGL is vendored, not committed, so a source archive has no `components/lvgl`. Run

    make -C host/render vendor

once (it fetches LVGL 9.2.2, the version the tree is built against). Without it every
render-level harness fails at the first object with a missing `lvgl.h`, and `make applayer`
reports "no such file: host/render/render".

## Repository layout

```
main/                            the entry point only: app_main calls qareen_start()
components/qareen/src/core/      app manager, permissions, scope, events, log, config, tasks,
                                 system state, evidence, time, lock, console
components/qareen/src/ui/        design system, widgets, screens, LVGL port
components/qareen/src/apps/      one file per application, manifest plus screen
components/qareen/src/net/       management access point and the HTTP surface
components/qareen/interfaces/    the only code that touches a driver
components/qareen/boards/        board profiles, pins, what each board has
components/lvgl/                 vendored LVGL 9.2.2, not committed: run
                                 `make -C host/render vendor` on a bare archive
docs/                            working method, reference study, plan, review, decisions,
                                 phases, flashing, recovery, generated claim register
host/                            desktop renderer and unit tests (not part of the firmware)
```

The platform is one component, so a second product (a Pi 5 target, a different
board) can depend on it without inheriting an application. Nothing above the
`interfaces/` directory includes a driver header.

## Documentation

| File | What it holds |
|---|---|
| [docs/WORKING-METHOD.md](docs/WORKING-METHOD.md) | the fixed study -> plan -> review -> fix -> implement order |
| [docs/REFERENCE-STUDY.md](docs/REFERENCE-STUDY.md) | Bruce and Marauder: licences, architecture, what we took |
| [docs/PLAN.md](docs/PLAN.md) | architecture, milestones, acceptance tests |
| [docs/PLAN-REVIEW.md](docs/PLAN-REVIEW.md) | 22 findings against the plan before any code |
| [docs/DECISIONS.md](docs/DECISIONS.md) | 33 decisions, each with its reason |
| [docs/PHASES.md](docs/PHASES.md) | per-app behaviour with and without hardware |
| [docs/FLASHING.md](docs/FLASHING.md) | flash from a clean machine |
| [docs/REPO.md](docs/REPO.md) | how this repo is pushed, and how to revoke that access |

## Licence

You may use, change and share this code, including commercially, as long as you keep the copyright and licence notices with it. If you ship a changed version, say plainly in the files you changed that you changed them and what you changed - the point of this project is that a record is honest, so a fork that edits the evidence system has to say so rather than pass its edits off as ours. It comes with no warranty. The full terms are in [LICENSE](LICENSE) (Apache-2.0), and [NOTICE](NOTICE) lists what is third-party and under what terms. Bruce is AGPL-3.0 and was read, not copied.
