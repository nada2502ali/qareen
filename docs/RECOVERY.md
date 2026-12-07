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
- **Secure Boot and flash encryption are never enabled by this firmware**, and no
  fuses are burned. If a unit arrives with them on, this procedure does not apply
  to it.

## 1. Software recovery, when the app still runs

    idf.py -p <port> flash monitor        # normal update

If the device boots but the UI is unusable, the console on UART0 answers:

    help          info          claims          time          case
    lock          lock set 1234                 lock clear 1234
    reboot

The console is the way back from a forgotten PIN only if the PIN is known; there
is deliberately no bypass, because a bypass would make the lock decorative.

## 2. Erase and reflash, when it does not

    idf.py -p <port> erase-flash
    idf.py -p <port> flash

`erase-flash` removes NVS as well, which clears the config: device token, AP
password, saved station credentials, PIN and case id all go back to unset. The
captures on the SD card are untouched, because they are not in flash.

## 3. Download mode, when the port does not appear

1. Hold BOOT, tap RESET, release BOOT. The chip enters its serial bootloader.
2. `esptool.py --chip esp32s3 -p <port> chip_id` should answer. If it does not,
   the cable or the port is the problem, not the firmware.
3. Flash as in step 2.

On a board whose chip predates date code 2219, use the UART header pins rather
than the native USB port.

## 4. What this procedure cannot do

- It cannot recover a unit with Secure Boot enabled and a lost signing key. That
  is the point of Secure Boot, and it is why this firmware does not turn it on.
- It cannot promise the filesystem survives: a power cut during a write is still
  a power cut. Config lives in NVS, which commits each write itself. Captures on
  the card are written straight to their final name, so a cut mid-write can leave
  a partial file: that is M2 in the defect register and it is still open.
- It cannot restore evidence that was never anchored. The chain in the evidence
  package is tamper-evident, not tamper-proof, and a wiped card takes it with it.
