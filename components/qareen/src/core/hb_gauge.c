#include "hb_gauge.h"

/* A gauge answers in little endian 16-bit words. */
int hb_gauge_decode_soc(const uint8_t b[2]) { return (int)((uint16_t)b[0] | ((uint16_t)b[1] << 8)); }
int hb_gauge_decode_mv(const uint8_t b[2]) { return (int)((uint16_t)b[0] | ((uint16_t)b[1] << 8)); }

/* StateOfCharge outside 0..100 is not a charge: it is a wrong device, a wrong register or a bus that returned
 * something. A stub that returns 78 must not be able to close this row, so the range is checked here and the caller
 * reports no hardware rather than the number. */
int hb_gauge_soc_ok(int soc) { return soc >= 0 && soc <= 100; }

/* 2.5 V to 4.4 V covers an empty to a full single cell with margin. The T-Deck's keyboard controller answers at the
 * same address as this gauge, and its bytes land far outside this window. */
int hb_gauge_mv_ok(int mv) { return mv >= 2500 && mv <= 4400; }
