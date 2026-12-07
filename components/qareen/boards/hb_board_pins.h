#pragma once
/* Bus numbers for the reference ESP32-S3 wiring.
 *
 * This header used to carry ten HB_PIN_* macros under the instruction "Change
 * here, not in drivers". Nothing read them: every pin the firmware touches comes
 * from the board profile, which is generated from the board's own manifest and
 * cites the vendor page it came from. Ten numbers in a header that no board's pin
 * map matched were a list waiting to be believed, and the host claimed a different
 * set again (Q82). The pin numbers live in
 * components/qareen/boards/manifests/*.json, one file per board; this header
 * carries only the two bus numbers the driver calls need. */
#define HB_I2C_PORT         0
#define HB_SPI_HOST         2   // SPI2_HOST
