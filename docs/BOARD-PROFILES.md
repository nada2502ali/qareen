# Board profiles: a board is a manifest entry and one interface file

Status: partly implemented. The manifest schema, the generated profile table
(`boards/hb_manifest_gen.c`, produced by `tools/boardgen.py` from the six files in
`boards/manifests/`) and the capability filter (`hb_caps_app_available()`) exist.
The rest of this document is still the plan it was written as: NRF24 and GPS have
no HAL file, no family has a host fake, and no manifest carries the `touch` block
specified below.

## Why

The board list is not three LilyGO panels. It is whatever handheld declares
itself, and the firmware should be told which one it is on rather than compiled
for it. Today `components/qareen/boards/hb_board_profile.c` carries a struct per
board and `hb_caps.c` answers availability from a static needs table. Both are
the right shape; neither is data.

## The manifest

One JSON file per board under `components/qareen/boards/manifests/<id>.json`,
embedded at build time and readable at run time. Fields:

```json
{
  "id": "t-embed",
  "vendor": "LilyGO",
  "mcu": "esp32-s3",
  "flash_mb": 16, "psram_mb": 8,
  "panel":  { "driver": "st7789", "w": 170, "h": 320, "offset": [0, 0], "bus": "spi2", "pins": {"cs": 10, "dc": 13, "sclk": 12, "mosi": 11, "rst": 9, "bl": 15} },
  "input":  { "model": "encoder", "pins": {"a": 2, "b": 1, "key": 0} },
  "buses":  { "spi2": {"sclk": 12, "mosi": 11, "miso": -1},
              "i2c0": {"sda": 18, "scl": 8} },
  "devices": [
    {"kind": "radio.subghz", "chip": "cc1101", "bus": "spi2", "cs": 17, "gdo0": 5},
    {"kind": "radio.nrf24",  "chip": "nrf24l01", "bus": "spi2", "cs": 16},
    {"kind": "nfc.reader",   "chip": "pn532", "bus": "i2c0"},
    {"kind": "ir.transceiver", "chip": "generic", "tx": 4, "rx": 6},
    {"kind": "gps",          "chip": "atgm336h", "uart": 1, "tx": 43, "rx": 44}
  ],
  "power": { "pwr_en": 46, "batt_adc": 4, "batt_divider": 2 },
  "storage": { "sd": {"clk": 39, "cmd": 41, "d0": 38, "d3": 40} },
  "touch": { "model": "xpt2046", "profile_id": 7, "cal": [0, 0, 0, 0] },
  "source": "LilyGO/T-Embed examples/factory/pin_config.h, read 2026-12-07"
}
```

`source` is not decoration: a pin list without a citation is a guess, and the
register treats a profile read from a vendor document as UNVERIFIED until a probe
on that board confirms it.

## The five capability families

Sub-GHz over CC1101, NRF24, NFC, IR and GPS are declared as a bus plus a device,
never as a build flag. The capability layer already turns a device bitmask into
an app availability answer (`hb_caps_app_available()`); the manifest sets that
bitmask, so the app lights up the day a board declares the hardware and no code
above the HAL changes.

Each family needs three things beyond the manifest entry: a HAL interface
(`hb_hal_subghz.c`, `hb_hal_nfc.c`, `hb_hal_ir.c` exist as stubs today; NRF24 and
GPS have no file at all), a host-side fake so the harness can run it, and a claim
row that states what the app can and cannot conclude.

## The porting contract

A new board is a manifest entry plus one interface file. If a new board needs a
change anywhere else, the abstraction is wrong and the change is the defect.

That is testable: the port checklist in CI builds a board whose manifest points
at a nonexistent panel driver and must fail with a manifest error, not a compile
error in a UI file.

## Tiers, in order

1. Our own class first: ESP32-S3 handhelds with an SPI panel (T-Deck, T-Embed,
   T-Watch S3, T-Display S3, Cardputer).
2. Keyboard and encoder boards next, because the input model is the second axis.
3. External radios once the capability arbiter and the manifest are real.

The census the matrix is built from is Launcher's device manifest: 79 builds
across 9 vendors with the chip per build. It is public, maintained, and it is a
better census than the handful of boards named in this repository's prose.

## Verification tiers, and the question this raises

The instruction is three tiers: SIMULATED (ran in the harness and matched its
golden frames), HARDWARE-PROVEN (ran on a real device), UNPROVEN.

The register today has four states: PROVEN, UNVERIFIED, UNPROVEN, REFUSED.
REFUSED is not a proof state at all, it is a decision, so it survives the change
as a separate axis. The collision is PROVEN and UNVERIFIED: under the new scheme
PROVEN becomes HARDWARE-PROVEN, and UNVERIFIED has no home. Two options: fold
UNVERIFIED into UNPROVEN, or keep four states where the top one is
HARDWARE-PROVEN and the harness tier sits below it. This needs a decision before
the register is rewritten, because it changes every row in CLAIMS.md.

## What this does not do

It does not make a claim provable. Nothing here promotes a row to
HARDWARE-PROVEN without a device; the harness can only ever produce SIMULATED,
and a build that compiles proves nothing at all.

## The T-Deck keyboard, as the vendor drives it

Read from LilyGo's own master example, `examples/Keyboard_T_Deck_Master/Keyboard_T_Deck_Master.ino`
in `Xinyuan-LilyGO/T-Deck` (MIT, dated 2023-05-30). That file is the T-Deck side of the
pair; the keyboard module runs its own firmware (the sibling `Keyboard_ESP32C3` example).

| Fact | Value |
|---|---|
| I2C address | `0x55` |
| Reading a key | a one-byte read; `0x00` means no key since the last read, anything else is the character |
| Backlight | write `0x01` then a level 0..255 |
| Default backlight | write `0x02` then a level 30..255, which ALT+B restores |
| Power | the peripheral rail pin must be high first, then about 500 ms for the module to boot |
| Interrupt | the line exists; the example does not use it to gate reads |

So the firmware writes nothing before a read, and a key arrives as an ASCII byte with the
module applying its own shift and function keys. Backspace, enter and tab arrive as
themselves. Our driver reads one byte per input poll rather than behind the interrupt
line, because the vendor reads unconditionally and no source we can cite states the
line's polarity; a byte at 50 Hz is a fraction of a 100 kHz bus, and guessing the polarity
wrong is a keyboard that never types (D100).

Not verified: that a real T-Deck behaves exactly as its example does, and whether the
module sends anything for its function keys that our mapping should treat differently.
