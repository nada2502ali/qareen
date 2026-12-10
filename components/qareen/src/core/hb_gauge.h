#pragma once
/* The fuel gauge's two registers, decoded. The decode is here rather than in the HAL so the host build compiles it
 * and a check can put bytes in and read a verdict out: the I2C read itself can only run on a board, but "is this a
 * charge at all" is arithmetic and belongs where it can be tested. */
#include <stdint.h>

int hb_gauge_decode_soc(const uint8_t b[2]);   /* little endian, percent */
int hb_gauge_decode_mv(const uint8_t b[2]);    /* little endian, millivolts */
int hb_gauge_soc_ok(int soc);                  /* 0..100 */
int hb_gauge_mv_ok(int mv);                    /* a single lithium cell's working range */
