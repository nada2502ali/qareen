# Where a board's pin map comes from

A manifest that declares a device must carry the pins that device needs, and the pins must come from a source a reader
can check. This file is that source list: one entry per board, with the URL it was read from and the date it was read.
A manifest with no entry here is a manifest whose pins nobody has checked, which is what the board-pins gate is for.

## t-embed-cc1101

Source: the vendor's pin map, `docs/pinmap_cn.md` in the T-Embed-CC1101 repository, read 2026-12-11.
  https://github.com/Xinyuan-LilyGO/T-Embed-CC1101/blob/master/docs/pinmap_cn.md

What was taken from it:
- Infrared: `BOARD_IR_EN` = GPIO2 (schematic net `IR_EN`), `BOARD_IR_RX` = GPIO1 (schematic net `IR_RX`). These are now
  `ir_tx` and `ir_rx` in the manifest.
- Battery: there is no battery ADC pin on this variant. The battery is `BQ27220` (fuel gauge, I2C 0x55) and `BQ25896`
  (charger, I2C 0x6B), both on the main I2C bus. So `batt_adc` was the wrong mechanism rather than a missing pin, and
  `HB_DEV_BATTERY` is not declared for this board. What the board does declare is `HB_DEV_FUEL_GAUGE`: the device type
  exists now (`hb_hal_power.c` reads command 0x2C for state of charge and 0x08 for voltage, and rejects a reading whose
  voltage is outside a cell's range - which is also what keeps the T-Deck's keyboard controller at the same address
  from answering as a battery), so the manifest names it and the battery row on this board is read from the gauge
  rather than left unsupported. Nothing here has been measured on the part.
- GPIO4, which a secondary source gives as this variant's battery sense, is the rotary encoder's A phase in the pin map
  (`ENCODER_INA`). The secondary source was wrong and the vendor's own table says so.

## t-display-s3

Source: the vendor's factory example pin header, `examples/factory/pin_config.h` in the T-Display-S3 repository, read
2026-12-11.
  https://github.com/Xinyuan-LilyGO/T-Display-S3/blob/main/examples/factory/pin_config.h

What was taken from it:
- Battery: `PIN_BAT_VOLT` = 4, which is the `batt_adc` the manifest already carried. The manifest now also declares
  `HB_DEV_BATTERY`, because the pin was there and the device that owns it was not named.
- SD: `PIN_SD_CMD` = 13, `PIN_SD_CLK` = 11, `PIN_SD_D0` = 12 - one data line, command and clock, with no chip select in
  the header at all. That is an SDMMC wiring, not SPI, and the manifest's SD fields and the board-pins gate both assume
  SPI with a `sd_cs`. So the CC1101-style fix does not apply here: this board needs either a schema that can say "SDMMC,
  no chip select" or a decision that the firmware only supports SPI cards. That is a decision, not a pin.

## Why the vendor table beats two agreeing secondary sources

For the CC1101's battery, two independent secondary sources gave IO04 as the battery sense. The vendor's own
schematic-derived table gives IO04 as the rotary encoder's A phase and no battery ADC at all - the battery is a BQ27220
fuel gauge on I2C. Two sources agreeing is not the same as a source that read the schematic, and this file exists so the
next manifest check starts from the second kind.
