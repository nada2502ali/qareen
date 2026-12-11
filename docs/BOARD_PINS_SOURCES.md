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
  `HB_DEV_BATTERY` is no longer declared for this board. The firmware has no fuel-gauge device type yet, so the board's
  battery is unsupported rather than mis-declared, and that is a product gap, not a manifest gap.
- GPIO4, which a secondary source gives as this variant's battery sense, is the rotary encoder's A phase in the pin map
  (`ENCODER_INA`). The secondary source was wrong and the vendor's own table says so.
