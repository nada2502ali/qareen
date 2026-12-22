# Board table

Generated from `components/qareen/boards/manifests/*.json` by `host/tests/gen_board_table.py`.
Do not edit: run the generator. The manifests are what the build obeys, and this file is the same facts
written for a person, so a pin here and a pin there cannot disagree.

A pin of `-1` is a line the board does not carry; a row that is absent is a field the manifest does not
have. Those are different facts and the difference matters to someone holding a meter.

## M5Stack Cardputer (`cardputer`)

- panel: ST7789 240x135
- flash: 8 MB
- panel controller: st7789v2
- input: KEYBOARD_MATRIX
- devices: KEYBOARD | SD | BATTERY

| line | pin |
| --- | --- |
| panel CS | 37 |
| panel DC | 34 |
| panel SCLK | 36 |
| panel MOSI | 35 |
| panel RST | 33 |
| backlight | 38 |
| SD CS | 12 |
| SD MOSI | 14 |
| SD MISO | 39 |
| SD SCLK | 40 |
| I2C SDA | 2 |
| I2C SCL | 1 |
| power enable | -1 |
| battery ADC | 10 |

Where these facts come from:
- panel_controller: docs.m5stack.com/en/core/Cardputer, 'Screen
- ST7789V2 @ 1.14 inch, 240 x 135 px'. The same page's ST7789V2 pin table lists one row of GPIOs (G38 G33 G34 G35 G36 G37) whose column order is not readable in the page as fetched, so no pin is claimed from it; the manifest's pins are unchanged.

Not in this manifest: radio CS, radio GDO0, radio SW0, radio SW1, radio BUSY, radio RST, radio DIO1, IR TX, IR RX, user key, encoder A, encoder B, encoder key.

## Generic ESP32-S3 (safe profile) (`safe-s3`)

- panel: NONE 0x0
- flash: not in the catalogue MB
- input: NONE
- devices: NONE

| line | pin |
| --- | --- |
| SD CS | -1 |
| I2C SDA | -1 |
| I2C SCL | -1 |
| power enable | -1 |
| battery ADC | -1 |

Not in this manifest: panel CS, panel DC, panel SCLK, panel MOSI, panel RST, backlight, SD MOSI, SD MISO, SD SCLK, radio CS, radio GDO0, radio SW0, radio SW1, radio BUSY, radio RST, radio DIO1, IR TX, IR RX, user key, encoder A, encoder B, encoder key.

## LilyGo T-Deck (`t-deck`)

- panel: ST7789 320x240
- flash: 16 MB
- input: TRACKBALL
- devices: SX1262 | KEYBOARD | TRACKBALL | SD | BATTERY

| line | pin |
| --- | --- |
| panel CS | 12 |
| panel DC | 11 |
| panel SCLK | 40 |
| panel MOSI | 41 |
| panel RST | -1 |
| backlight | 42 |
| SD CS | 39 |
| SD MOSI | 41 |
| SD MISO | 38 |
| SD SCLK | 40 |
| radio CS | 9 |
| radio BUSY | 13 |
| radio RST | 17 |
| radio DIO1 | 45 |
| I2C SDA | 18 |
| I2C SCL | 8 |
| power enable | 10 |
| battery ADC | 4 |
| user key | -1 |
| encoder A | 3 |
| encoder B | 2 |
| encoder key | 0 |

Not in this manifest: radio GDO0, radio SW0, radio SW1, IR TX, IR RX.

## LilyGo T-Display S3 (`t-display-s3`)

- panel: ST7789_I80 170x320
- flash: 16 MB (wiki.lilygo.cc t-display-s3 specification table, "Flash | 16MB", read 2026-12-22)
- PSRAM: 8 MB
- input: SERIAL
- devices: SD | BATTERY

| line | pin |
| --- | --- |
| panel CS | 6 |
| panel DC | 7 |
| panel SCLK | -1 |
| panel MOSI | -1 |
| panel RST | 5 |
| backlight | 38 |
| I2C SDA | 18 |
| I2C SCL | 17 |
| power enable | 15 |
| battery ADC | 4 |

Where these facts come from:
- psram_mb: github.com/Xinyuan-LilyGO/T-Display-S3 README table, 'T-Display-S3
- ESP32-S3R8
- 16MB
- 8MB(OPI)
- 170x320' - the OPI part is why the number is 8 and not a guess.

Not in this manifest: SD CS, SD MOSI, SD MISO, SD SCLK, radio CS, radio GDO0, radio SW0, radio SW1, radio BUSY, radio RST, radio DIO1, IR TX, IR RX, user key, encoder A, encoder B, encoder key.

## LilyGo T-Embed CC1101 (`t-embed-cc1101`)

- panel: ST7789 170x320
- flash: 16 MB
- PSRAM: 8 MB
- panel controller: st7789
- input: ENCODER
- devices: CC1101 | PN532 | IR | ENCODER | SD | FUEL_GAUGE

| line | pin |
| --- | --- |
| panel CS | 41 |
| panel DC | 16 |
| panel SCLK | 11 |
| panel MOSI | 9 |
| panel RST | -1 |
| backlight | 21 |
| SD CS | 13 |
| SD MOSI | 9 |
| SD MISO | 10 |
| SD SCLK | 11 |
| radio CS | 12 |
| radio GDO0 | 3 |
| radio SW0 | 48 |
| radio SW1 | 47 |
| I2C SDA | 8 |
| I2C SCL | 18 |
| IR TX | 2 |
| IR RX | 1 |
| power enable | 15 |
| battery ADC | -1 |
| user key | 6 |
| encoder A | 4 |
| encoder B | 5 |
| encoder key | 0 |

Where these facts come from:
- panel_controller and psram_mb: github.com/Xinyuan-LilyGO/T-Embed-CC1101 README, 'Display IC
- ST7789 (320x170)' and 'Flash / PSRAM
- 16M / 8M'.

Not in this manifest: radio BUSY, radio RST, radio DIO1.

## LilyGo T-Embed (`t-embed`)

- panel: ST7789 170x320
- flash: 16 MB
- input: ENCODER
- devices: ENCODER | SD | BATTERY

| line | pin |
| --- | --- |
| panel CS | 10 |
| panel DC | 13 |
| panel SCLK | 12 |
| panel MOSI | 11 |
| panel RST | 9 |
| backlight | 15 |
| SD CS | 39 |
| SD MOSI | 41 |
| SD MISO | 38 |
| SD SCLK | 40 |
| I2C SDA | 18 |
| I2C SCL | 8 |
| power enable | 46 |
| battery ADC | 4 |
| user key | -1 |
| encoder A | 2 |
| encoder B | 1 |
| encoder key | 0 |

Not in this manifest: radio CS, radio GDO0, radio SW0, radio SW1, radio BUSY, radio RST, radio DIO1, IR TX, IR RX.
