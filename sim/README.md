# sim/ - running the real firmware image without a board

**Status on 2026-12-07: no part of Qareen runs under either simulator yet.**
Espressif QEMU boots the real image and stops in the PSRAM probe; a PSRAM-free
variant gets further and stalls in early `cpu_start` before `app_main`. Wokwi
can host an ESP32-S3 project and models octal PSRAM and an SPI LCD, but its
web editor takes firmware only through a native OS file dialog, which a remote
browser cannot drive, and its CLI needs a Wokwi CI token. Retry only when
something external changes: a QEMU build that models octal PSRAM or gets past
the early stall, a person at a local browser, or a Wokwi CI token.

Two simulator routes were evaluated on 2026-12-07. Neither is a substitute for
the board. What follows is what was actually observed, not what the vendors claim.

## Route A: Espressif QEMU, machine esp32s3 - boots, then dies at PSRAM

Status: **the real image boots and stops in the PSRAM probe.**

How to run (from the project root, with ESP-IDF 5.5.6 exported):

    python $IDF_PATH/tools/idf_tools.py install qemu-xtensa   # once, if missing
    idf.py -B build build
    sim/run-qemu.sh 20

`run-qemu.sh` builds the flash image from `build/flasher_args.json`, pads it to
16 MB, boots `qemu-system-xtensa -machine esp32s3` and prints the interesting
lines. Full serial logs land in `sim/out/`.

Observed, 2026-12-07 (log in `results/2026-12-07-qemu-octal-psram-abort.log`):

- ROM boot, second-stage bootloader, partition table parse: all fine. The
  emulator accepts the 16 MB image and the custom table at 0x8000.
- `Loaded app from partition at offset 0x20000`, `Set actual ota_seq=1` - the
  OTA selection path runs.
- Then: `E octal_psram: PSRAM chip is not connected, or wrong PSRAM line mode`
  and `E cpu_start: Failed to init external RAM!` followed by `abort()` and a
  reboot loop. Same result on every pass.

Why: sdkconfig is `CONFIG_SPIRAM=y` with `CONFIG_SPIRAM_MODE_OCT`. This QEMU
build has PSRAM code in it (quad-mode `ssi_psram`, and strings for octal
latency), but the esp32s3 machine exposes no PSRAM property, and the octal
chip the IDF driver probes for is not modelled. `-machine esp32s3,psram=8`
is rejected: `Property 'esp32s3-machine.psram' not found`.

What this means for the firmware, and it is the useful part: the abort happens
inside `cpu_start` before `app_main`, so `hb_board_profile`'s boot probe never
gets to run. The safe-profile fallback cannot catch a PSRAM that is absent at
startup, because ESP-IDF aborts first. On a real board with the PSRAM actually
fitted this path is not exercised; on a board with a bad or missing PSRAM die
the device reboots forever with no screen and no log line of ours. That is a
defect in its own right, not a simulator artefact.

## Diagnostic variants (not the product image)

Two extra builds answer "how far does it get without octal PSRAM". They are
built in separate build directories from a modified sdkconfig copy, they change
no source, and they are never a deliverable:

- `build-nopsram` (`# CONFIG_SPIRAM is not set`): boots, prints the full app
  init block, then stalls at about 175 ms right after
  `W eFuse: calibration efuse version does not match` and never prints
  `cpu_start: Starting scheduler` or any of our own log lines. Same with
  `-smp 2`. So QEMU does not reach `app_main` for this firmware either way; the
  octal build dies at PSRAM, the PSRAM-free build stalls in early cpu_start.
  Logs: `results/2026-12-07-qemu-nopsram-stall.log`,
  `results/2026-12-07-qemu-nopsram-smp2-stall.log`.
- A quad-mode variant was not built: QEMU has quad PSRAM code, but nothing in
  the esp32s3 machine exposes it, so it would not change the result.

## Route B: Wokwi - reachable, but its firmware upload is a native file dialog

Wokwi documents an ESP32-S3-DevKitC-1 board and custom application firmware:
press F1 in the editor, "Upload Firmware and Start Simulation", pick a .bin.
Per its own docs it supports 16 MB flash, 8 MB PSRAM with `psramType: "octal"`,
and a simulated WiFi stack; Bluetooth is listed as not implemented for every
chip. The Wokwi CLI and VS Code extension take `wokwi.toml` + the build output
instead of the web upload.

That matters because Wokwi models exactly the two things QEMU does not: octal
PSRAM and an SPI LCD, and it is the only route that could show a display frame
at all.

What was tried on 2026-12-07, in the cloud browser, on
https://wokwi.com/projects/new/esp32-s3 (no account needed to open a project):

- The project opens with the ESP32-S3-DevKitC-1 part, and the editor's command
  palette does contain "Upload Firmware and Start Simulation...", reached by
  the F1 command palette (dispatched synthetically; the palette lists 146
  commands and filters to that one).
- Choosing it opens the operating system's file picker. The page creates no
  `input[type=file]`, so a remote browser has nothing to hand the file to.
  "Upload file(s)..." in the file menu behaves the same way.
- Blocked, therefore, on this route: the firmware cannot be delivered to the
  web editor without a human clicking a local file dialog. The VS Code
  extension and the CLI take `wokwi.toml` plus the build output instead, and
  the CLI needs a Wokwi CI token from a paid plan.

So Wokwi remains the promising route for a display frame, but it needs either a
person at a local browser or a Wokwi CI token. Neither exists here.

## What neither route can prove

- The radio. No ESP32-S3 emulator models Wi-Fi or BLE at the PHY level. B1
  (deauth), B2 (coexistence penalty), H7 (PMF on a real network) and the
  capture-loss figure stay bench items. A green emulator run says nothing
  about them.
- Flash encryption and secure boot end to end. QEMU models eFuse and AES, so
  code paths can run, but the result is not evidence that a fused part behaves
  the same way.
- Timing. Every number in the design package is a measurement on silicon.
- The panel and touch. Unless a display part is wired in, the UI is exercised
  only as far as the flush callback.

## Host renderer is not this

`host/render` renders the UI on a desktop with 32-bit colour and a 2 MB LVGL
heap. The device is 16-bit with a 64 KB heap. A frame from `host/render` and a
frame from an emulator are not the same artefact.
