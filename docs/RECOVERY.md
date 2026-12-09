# Recovery

Every board in the matrix has to be recoverable by a person with a USB cable and
no working firmware. This file is the procedure; nothing in it has been run on
hardware here, because no board exists in this workspace, so it is written from
the silicon documentation and marked as unverified where that matters.

## Before anything: what can go wrong

- **USB-OTG download is disabled on ESP32-S3 chips before date code 2219** and
  cannot be re-enabled (errata USBOTG-4289). A board built with an earlier chip
  cannot be flashed over its native USB. Check the date code before assembly.
- **Anti-rollback allows sixteen increments for the life of the device**, and the
  `factory` and `test` partition subtypes are not supported on this part. The
  "erase otadata and fall back to factory" advice found online does not apply
  here: with no factory partition there is nothing to fall back to. Keep the
  increment ladder for security fixes only.
- **Secure Boot and flash encryption are not enabled by this firmware as it
  ships, and no fuses are burned** (D130, 2026-12-09: the first unit burns
  nothing). If a unit arrives with them on, this procedure does not apply to it.

## 1. Software recovery, when the app still runs

    idf.py -p <port> flash monitor        # normal update

If the device boots but the UI is unusable, the console on UART0 answers:

    help          info          claims          time          case
    lock          lock set 1234                 lock clear 1234
    reboot

`lock set` writes a PIN only when none is set, and `lock clear <pin>` refuses a
wrong one, so a PIN is changed by proving the old one first: `lock clear 1234`,
then `lock set 5678`. There is no way past the PIN from the device itself,
because a way past it would make the lock decorative. A forgotten PIN is cleared
by step 2 below, which erases flash from a workstation: that is a cable, not a
bypass, and the lock claims nothing against a person who has one.

What the lock covers is the glass. With a PIN set, the device opens on the lock
screen (`hb_ui.c:1231`) and the PIN is checked as a salted SHA-256 with five
tries and a doubling wait. The count and the wait are kept in NVS (Q315), so
unplugging the device repeats the penalty rather than clearing it; time spent
powered off does not count toward the wait. It does not encrypt flash: the config in NVS, the
captures in the storage partition and the firmware are all readable with the device in a
reader, which is why the screen's own sentence is "PIN locks this screen, not the
flash".

## 2. Erase and reflash, when it does not

    idf.py -p <port> erase-flash
    idf.py -p <port> flash

`erase-flash` erases the whole 16 MB chip, and that includes the record. The evidence chain, the cases,
the captures and the logs live in the `storage` partition at `0xC20000` (`0x3D0000`) - a FAT filesystem
in the same flash. There is no SD card path in this build at all: nothing in the tree calls
`esp_vfs_fat_sdmmc_mount`, `sdmmc_host_init` or `sdmmc_card_init`, and `sd_cs` is claimed as a pin and
never used to mount anything. (This paragraph used to say the captures were untouched "because they are
not in flash", which was wrong, and an operator following it to clear a forgotten PIN destroyed the one
thing this device exists to keep - Q349 closed.)

So `erase-flash` is the right thing before a unit leaves your hands and the wrong thing to do to a PIN
you have forgotten. To clear the PIN and keep the record, erase the NVS partition only:

    esptool.py -p <port> erase_region 0x9000 0x6000
    idf.py -p <port> flash

That clears everything NVS holds - device token, AP password, saved station credentials, the PIN, the
attempt count and its wait, and the case id - and leaves the storage partition alone, so the chain, the
cases and the captures survive. The firmware carries no erase path at all (Q349 closed: a wipe with no caller, no confirmation on the
glass and no record before it is a liability, not a capability), so a workstation is the
only route today.

## 3. Download mode, when the port does not appear

1. Hold BOOT, tap RESET, release BOOT. The chip enters its serial bootloader.
2. `esptool.py --chip esp32s3 -p <port> chip_id` should answer. If it does not,
   the cable or the port is the problem, not the firmware.
3. Flash as in step 2.

On a board whose chip predates date code 2219, use the UART header pins rather
than the native USB port.

## 4. What this procedure cannot do

- It cannot recover a unit with Secure Boot enabled and a lost signing key. That
  is the point of Secure Boot, and it is why this firmware as it ships does not
  turn it on: the release target that does (D35) needs a signer, an over-the-air
  update path and a recorded key ceremony first (D130).
- It cannot promise the filesystem survives: a power cut during a write is still
  a power cut. Config lives in NVS, which commits each write itself. Captures on
  the card are written straight to their final name, so a cut mid-write can leave
  a partial file: that is M2 in the defect register and it is still open.
- It cannot restore evidence that was never anchored. The chain in the evidence
  package is tamper-evident, not tamper-proof, and a wiped card takes it with it.
