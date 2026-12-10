# Flashing from a clean machine

Tested as a build on Linux with ESP-IDF v5.5.6. Not yet tested on a physical board: read the
last section before you trust the first boot.

## 1. Toolchain

```bash
sudo apt install -y git wget flex bison gperf python3 python3-pip python3-venv \
                    cmake ninja-build ccache libffi-dev libssl-dev dfu-util libusb-1.0-0

git clone -b v5.5.6 --depth 1 --recurse-submodules --shallow-submodules \
    https://github.com/espressif/esp-idf.git ~/esp-idf
cd ~/esp-idf && ./install.sh esp32s3 && . ./export.sh
```

`install.sh` downloads the Xtensa toolchain into `~/.espressif` (about 3 GB).

## 2. Build

```bash
cd qareen
idf.py -B build set-target esp32s3
idf.py -B build build
```

Expected: `build/qareen.bin` at 1,738,880 bytes, measured on the T-Embed CC1101 profile at this commit, with a
20,464-byte bootloader. The app partition is 6,291,456 bytes, so there is room for the phase 2 work - and the
image-fit gate refuses a build that does not fit the board it is for, so this number moving is a gate failure rather
than a surprise. (The guide said "roughly 1.4 MB" for a long time; no build in this tree has measured that, and a
figure nobody re-measured is how a reader ends up unable to tell a good build from a bad one.)

## 3. Flash

```bash
idf.py -B build -p /dev/ttyACM0 flash monitor
```

`/dev/ttyACM0` is the USB port on most S3 devkits; on macOS it is `/dev/cu.usbmodem*`. If the
port does not appear, hold BOOT, tap RESET, release BOOT.

Without `idf.py` (esptool directly):

```bash
python -m esptool --chip esp32s3 -b 460800 --before default_reset --after hard_reset \
  write_flash --flash_mode dio --flash_size 16MB --flash_freq 80m \
  0x0     build/bootloader/bootloader.bin \
  0x8000  build/partition_table/partition-table.bin \
  0xf000  build/ota_data_initial.bin \
  0x20000 build/qareen.bin
```

## 4. Partition table

| Name | Type | Offset | Size |
|---|---|---|---|
| nvs | data/nvs | 0x9000 | 24 KB |
| otadata | data/ota | 0xf000 | 8 KB |
| phy_init | data/phy | 0x11000 | 4 KB |
| ota_0 | app | 0x20000 | 6 MB |
| ota_1 | app | 0x620000 | 6 MB |
| storage | data/fat | 0xC20000 | 3.8 MB |

`storage` is formatted on first mount and holds `logs/`, `cases/`, `exports/`.

## 5. First boot

1. Splash for about 1.8 s, then the launcher.
2. The status bar shows the board id, profile and module count detected at boot.
3. If a module is not wired, its app opens and says "not present". That is the expected state on
   a bare devkit.
4. Settings -> Permissions starts with storage read/write and network read granted, everything
   else off. Grant what you need; gated apps will not start without it.

## 6. Display

The build drives a panel. `components/qareen/interfaces/hb_panel.c` brings up an ST7789 through esp_lcd over SPI
(`esp_lcd_panel_io_spi` and `esp_lcd_new_panel_st7789`), and `components/qareen/src/ui/hb_display.c` calls
`hb_panel_init()` and takes its width and height from `hb_panel_width()` and `hb_panel_height()` rather than from a
constant, so the resolution comes from the active board profile. What is not measured: no panel in this project has
ever been lit. There is no board, so the code path compiles and is exercised on the host only through the harness's
own flush, and the panel pins are the manifest's word until someone puts a meter on them (Q644 and the hardware
checklist in `docs/HARDWARE-VERIFICATION.md`). A build for a board whose manifest names no panel falls back to the
safe profile, and that fallback is what draws nothing.

## 7. Known untested paths

- Wi-Fi scan, BLE scan, promiscuous monitoring: written against ESP-IDF APIs, never executed on
  a board.
- I2C/SPI module detection: depends on the pins in `main/hal/hb_board_pins.h`.
- Battery ADC: assumes a 1:2 divider on GPIO3.
- OTA rollback: mechanics are in place; a real update has not been performed.

## A killed build leaves an empty `build/qareen.elf`, and the next build blames the ELF

If a build is interrupted - a tool timeout, a closed terminal, a `Ctrl-C` - it can leave `build/qareen.elf` at
zero bytes. The next build then reports

```
A fatal error occurred: Failed to read a valid ELF header from .../build/qareen.elf: unpack requires a buffer of 52 bytes
```

which reads like a toolchain or linker fault and is neither: the source is fine and the ELF is empty. `rm -f
build/qareen.elf` and build again. The same applies to `build/qareen.bin` when a binary step was cut off mid-write.

## The screen stays dark after holding the back button through a reset

On the T-Display-S3 the back gesture is a long press of BOOT, and BOOT is GPIO0 - the strapping pin. If the board
resets while that button is held (a brownout on battery, a watchdog, or a hand that resets it), the chip comes up in
download mode instead of running the firmware. The symptom is a dark screen that a power cycle does not fix, because
the ROM is waiting for a flash tool.

Press RST and let go of BOOT. If that does not clear it, hold BOOT, tap RST, release BOOT - that is the same download
sequence, and `esptool.py chip_id` will answer. Then flash again.

This is a property of the board, not a fault in the firmware. D141 records it as a known hazard accepted for the
ergonomics of a two-button device.
