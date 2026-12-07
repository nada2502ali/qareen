# Running Qareen without a board

There is still no Qareen hardware. Everything in this repository is
compile-verified, and the UI is checked by rendering it on a desktop. Since
2026-12-07 there is a third route: the real firmware image booting in
Espressif's QEMU. This page says how, and exactly how far it gets.

**The answer today is: not to `app_main`.** With octal PSRAM modelled, QEMU
aborts in the PSRAM probe; without PSRAM it stalls in early `cpu_start`. The
emulator build that drops the ADC path reaches `Calling app_main()`, which is
where it stops. QEMU cannot run this project today; the logs are in
`sim/results/` and the defect register carries the test that would close it
(`T-H13`).

The harness itself lives in `sim/` and was written separately; its `README.md`
carries the route comparison and the vendor claims. This page is the operator's
note: what works today, what stops, and what a green run does and does not prove.

## What it takes

    python $IDF_PATH/tools/idf_tools.py install qemu-xtensa
    idf.py -B build build
    sim/run-qemu.sh 40

`run-qemu.sh` merges the flash image from `build/flasher_args.json`, pads it to
16 MB and boots `qemu-system-xtensa -machine esp32s3`. Set `BUILD=build-sim` to
boot the emulator build described below.

On a host whose QEMU is missing `libslirp.so.0`, unpack the distro package and
put its library directory on `LD_LIBRARY_PATH`. On Ubuntu 22.04 that is
`libslirp0_4.6.1-1build1_amd64.deb` from the archive; no root is needed:

    dpkg-deb -x libslirp0_*.deb /tmp/slirp
    export LD_LIBRARY_PATH=/tmp/slirp/usr/lib/x86_64-linux-gnu:$LD_LIBRARY_PATH

That is a packaging gap on the host, not a firmware problem.

## What the emulator does with the shipped image

The shipped build boots the ROM loader, the second-stage bootloader, the
partition table, the OTA selection and the app image, then stops at two places
that QEMU does not model:

1. **The octal PSRAM.** `-machine esp32s3` has no PSRAM property and does not
   model the octal die. With `CONFIG_SPIRAM_IGNORE_NOTFOUND=y` (register H13)
   the boot now says `Failed to init external RAM; continuing without it` and
   carries on instead of aborting and rebooting forever.
2. **The SAR ADC.** ESP-IDF's `esp_adc` component runs a hardware
   self-calibration from a constructor before `app_main`, polling a SAR done
   bit that QEMU never sets. The boot spins there.

Logs for both: `sim/results/2026-12-07-qemu-octal-psram-abort.log` (before the
fix), `sim/results/2026-12-07-h13-fixed-boot-continues.log` (after it, shipped
build), `sim/results/2026-12-07-h13-fixed-sim-build-reaches-app-main.log`.

## The emulator build

`idf.py -B build-sim -DSIM_NO_ADC=ON -DSDKCONFIG=sdkconfig.sim build` compiles
`interfaces/hb_hal_power.c` without the ADC and die-temperature paths, so the
SAR constructor is never linked in. With that build the boot reaches
`Calling app_main()`.

This is an emulator-only build. The shipped image keeps the ADC: battery
voltage and die temperature are real measurements on a real board, and the
emulator has neither. Nothing in `build-sim` is ever flashed.

## What a green emulator run proves, and what it does not

It proves the image boots, that the boot path survives missing external RAM,
and that our own initialisation runs on the real toolchain and the real RTOS.

It proves nothing about the radio, the panel, the touch or the timing. No
ESP32-S3 emulator models Wi-Fi or BLE at the PHY level, QEMU has no LCD
controller, and every number in the design package is a measurement on silicon.
A frame from `host/render` and a frame from the emulator are not the same
artefact, and neither is a photograph of a board.
