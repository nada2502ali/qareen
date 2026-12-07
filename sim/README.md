# sim/ - running the real firmware image without a board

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

## Route B: Wokwi - not yet run, and it is the better fit on paper

Wokwi documents an ESP32-S3-DevKitC-1 board and custom application firmware:
press F1 in the editor, "Upload Firmware and Start Simulation", pick a .bin.
Per its own docs it supports 16 MB flash, 8 MB PSRAM with `psramType: "octal"`,
and a simulated WiFi stack; Bluetooth is listed as not implemented for every
chip. The Wokwi CLI and VS Code extension take `wokwi.toml` + the build output
instead of the web upload.

That matters because Wokwi models exactly the two things QEMU does not: octal
PSRAM and an SPI LCD. A Qareen frame could in principle be seen there. It is
also the only route that can show a display at all, since QEMU esp32s3 has no
LCD controller.

Open questions for the next pass: whether the web editor accepts a 1.4 MB merged
image without an account, whether our ST7789 panel driver talks to a Wokwi
display part, and whether the WiFi model is deep enough to be worth anything
(it is a packet-level model, not an RF model).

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
