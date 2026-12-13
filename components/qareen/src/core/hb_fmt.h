/* Q843: a number with a fixed number of decimals, without the float formatter.
 *
 * The device links newlib's nano format (CONFIG_LIBC_NEWLIB_NANO_FORMAT), which has no %f, and the four readouts that
 * used one - a sensor value, the sub-GHz frequency twice, the SoC temperature - go through here instead. Rounds half
 * away from zero and keeps the sign, because two of the four can be negative. It lives in core with no LVGL include so
 * that a host suite can compare it against printf at the sample points rather than trusting it.
 */
#ifndef HB_FMT_H
#define HB_FMT_H

#include <stddef.h>

void hb_fmt_dec(char *out, size_t n, float v, int decimals);

#endif
